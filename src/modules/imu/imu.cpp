#include "imu.h"

#if HAS_BMI270

#include "bosch/bmi270.h"
#include "core/bus_HAL.h"
#include "globals.h"
#include <Wire.h>

/*
 * Initialization follows the vendored Bosch BMI270 Sensor API (./bosch/,
 * BSD-3-Clause; bmi2.c/h v2.113.0 and bmi270.c/h v2.86.1 as shipped by
 * https://github.com/boschsensortec/BMI270_SensorAPI), which performs the soft
 * reset, chip id check and the mandatory 8 KiB configuration-file upload over I2C.
 */

namespace {

enum class ImuState : uint8_t { Unknown, Absent, Ready };

struct ImuBus {
    TwoWire *wire = nullptr;
    uint8_t addr = BMI2_I2C_PRIM_ADDR;
};

ImuBus imuBus;
struct bmi2_dev imuDev;
ImuState imuState = ImuState::Unknown;
bool imuSuspended = false;

// ±8 g over a 16-bit sample: 32768 / 8 = 4096 LSB/g.
constexpr float IMU_ACC_LSB_PER_G = 4096.0f;
// ±2000 dps over a 16-bit sample: 32768 / 2000 = 16.384 LSB/(deg/s).
constexpr float IMU_GYR_LSB_PER_DPS = 16.384f;

bool imuReadRegisters(uint8_t reg, uint8_t *data, uint32_t len) {
    TwoWire *wire = imuBus.wire;
    if (wire == nullptr) return false;
    wire->beginTransmission(imuBus.addr);
    wire->write(reg);
    if (wire->endTransmission(false) != 0) return false;
    if (wire->requestFrom((uint8_t)imuBus.addr, (size_t)len) != len) return false;
    for (uint32_t i = 0; i < len; i++) data[i] = (uint8_t)wire->read();
    return true;
}

BMI2_INTF_RETURN_TYPE imuI2cRead(uint8_t reg_addr, uint8_t *reg_data, uint32_t len, void *intf_ptr) {
    (void)intf_ptr;
    return imuReadRegisters(reg_addr, reg_data, len) ? BMI2_INTF_RET_SUCCESS : -1;
}

BMI2_INTF_RETURN_TYPE imuI2cWrite(uint8_t reg_addr, const uint8_t *reg_data, uint32_t len, void *intf_ptr) {
    (void)intf_ptr;
    TwoWire *wire = imuBus.wire;
    if (wire == nullptr) return -1;
    wire->beginTransmission(imuBus.addr);
    wire->write(reg_addr);
    if (wire->write(reg_data, (size_t)len) != len) {
        wire->endTransmission();
        return -1;
    }
    return wire->endTransmission() == 0 ? BMI2_INTF_RET_SUCCESS : -1;
}

void imuDelayUs(uint32_t period_us, void *intf_ptr) {
    (void)intf_ptr;
    if (period_us == 0) return;
    if (period_us >= 1000) delay((period_us + 999) / 1000);
    else delayMicroseconds(period_us);
}

bool imuHasSysBus() {
    return bruceConfigPins.sys_i2c.sda != GPIO_NUM_NC && bruceConfigPins.sys_i2c.scl != GPIO_NUM_NC;
}

// ACKs and chip id 0x24 must both answer; anything else on 0x68 is not a BMI270.
bool imuProbe() {
    if (!imuHasSysBus()) return false;
    imuBus.wire = getSysI2CBus();
    if (imuBus.wire == nullptr) return false;

    imuBus.wire->beginTransmission(imuBus.addr);
    if (imuBus.wire->endTransmission() != 0) return false;

    uint8_t chip_id = 0;
    return imuReadRegisters(BMI2_CHIP_ID_ADDR, &chip_id, 1) && chip_id == BMI270_CHIP_ID;
}

bool imuEnableSensors() {
    static const uint8_t sensors[2] = {BMI2_ACCEL, BMI2_GYRO};
    return bmi2_sensor_enable(sensors, 2, &imuDev) == BMI2_OK;
}

bool imuBringUp() {
    imuDev.intf = BMI2_I2C_INTF;
    imuDev.intf_ptr = &imuBus;
    imuDev.read = imuI2cRead;
    imuDev.write = imuI2cWrite;
    imuDev.delay_us = imuDelayUs;
    imuDev.read_write_len = 32;
    imuDev.config_file_ptr = nullptr;

    if (bmi270_init(&imuDev) != BMI2_OK) return false;

    struct bmi2_sens_config config[2] = {};
    config[0].type = BMI2_ACCEL;
    config[1].type = BMI2_GYRO;
    if (bmi2_get_sensor_config(config, 2, &imuDev) != BMI2_OK) return false;

    config[0].cfg.acc.odr = BMI2_ACC_ODR_100HZ;
    config[0].cfg.acc.range = BMI2_ACC_RANGE_8G;
    config[0].cfg.acc.bwp = BMI2_ACC_NORMAL_AVG4;
    config[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;

    config[1].cfg.gyr.odr = BMI2_GYR_ODR_100HZ;
    config[1].cfg.gyr.range = BMI2_GYR_RANGE_2000;
    config[1].cfg.gyr.bwp = BMI2_GYR_NORMAL_MODE;
    config[1].cfg.gyr.noise_perf = BMI2_POWER_OPT_MODE;
    config[1].cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;

    if (bmi2_set_sensor_config(config, 2, &imuDev) != BMI2_OK) return false;

    return imuEnableSensors();
}

bool imuEnsureActive() {
    if (imuState != ImuState::Ready) return false;
    if (!imuSuspended) return true;
    if (bmi2_set_adv_power_save(BMI2_DISABLE, &imuDev) != BMI2_OK) return false;
    if (!imuEnableSensors()) return false;
    imuSuspended = false;
    return true;
}

bool imuReadSample(struct bmi2_sens_data &data) {
    if (!imuEnsureActive()) return false;
    data = {};
    return bmi2_get_sensor_data(&data, &imuDev) == BMI2_OK;
}

} // namespace

bool imuInit() {
    if (imuState == ImuState::Ready) return imuEnsureActive();
    if (imuState == ImuState::Absent) return false;

    if (!imuProbe()) {
        imuState = ImuState::Absent;
        return false;
    }
    if (!imuBringUp()) return false;

    imuState = ImuState::Ready;
    imuSuspended = false;
    return true;
}

bool imuAvailable() { return imuInit(); }

bool imuReadAccel(float &x, float &y, float &z) {
    struct bmi2_sens_data data;
    if (!imuReadSample(data)) return false;
    x = data.acc.x / IMU_ACC_LSB_PER_G;
    y = data.acc.y / IMU_ACC_LSB_PER_G;
    z = data.acc.z / IMU_ACC_LSB_PER_G;
    return true;
}

bool imuReadGyro(float &x, float &y, float &z) {
    struct bmi2_sens_data data;
    if (!imuReadSample(data)) return false;
    x = data.gyr.x / IMU_GYR_LSB_PER_DPS;
    y = data.gyr.y / IMU_GYR_LSB_PER_DPS;
    z = data.gyr.z / IMU_GYR_LSB_PER_DPS;
    return true;
}

float imuReadTemp() {
    if (!imuEnsureActive()) return 0.0f;
    int16_t raw = 0;
    if (bmi2_get_temperature_data(&raw, &imuDev) != BMI2_OK) return 0.0f;
    return (float)raw / 512.0f + 23.0f;
}

void imuSuspend() {
    if (imuState != ImuState::Ready || imuSuspended) return;
    static const uint8_t sensors[2] = {BMI2_ACCEL, BMI2_GYRO};
    if (bmi2_sensor_disable(sensors, 2, &imuDev) != BMI2_OK) return;
    bmi2_set_adv_power_save(BMI2_ENABLE, &imuDev);
    imuSuspended = true;
}

#endif
