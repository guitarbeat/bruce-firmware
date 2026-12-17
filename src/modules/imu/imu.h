#pragma once

#include <precompiler_flags.h>

/*
 * Bosch BMI270 6-axis IMU (accelerometer + gyroscope) on the system I2C bus.
 * Currently present on the M5Stack Cardputer ADV only, at address 0x68 on the
 * bus shared by the TCA8418 keyboard and the ES8311 codec (SDA 8 / SCL 9).
 *
 * The driver only compiles when HAS_BMI270 is enabled by the board (see
 * precompiler_flags.h); on every other board the API below is an inline no-op
 * that reports "unavailable".
 */

#if HAS_BMI270

/* Detects and initializes the IMU (lazy, cached). A missing IMU is remembered,
 * so the bus is probed at most once per boot; a failed initialization is retried
 * on the next call. Returns true once the IMU is ready for reads. */
bool imuInit();

/* True when a BMI270 is present and configured. Detects the IMU on first call
 * (same as imuInit()) and is safe on boards without the hardware. */
bool imuAvailable();

/* Latest accelerometer sample in g. Returns false when the IMU is not available. */
bool imuReadAccel(float &x, float &y, float &z);

/* Latest gyroscope sample in degrees per second. Returns false when unavailable. */
bool imuReadGyro(float &x, float &y, float &z);

/* Die temperature in degrees Celsius, or 0 when the IMU is not available. */
float imuReadTemp();

/* Puts the IMU into low-power suspend; the next read wakes the sensors again. */
void imuSuspend();

#else

inline bool imuInit() { return false; }
inline bool imuAvailable() { return false; }
inline bool imuReadAccel(float &, float &, float &) { return false; }
inline bool imuReadGyro(float &, float &, float &) { return false; }
inline float imuReadTemp() { return 0.0f; }
inline void imuSuspend() {}

#endif
