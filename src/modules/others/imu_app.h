#ifndef __IMU_APP_H__
#define __IMU_APP_H__

#include <precompiler_flags.h>

/*
 * IMU viewer: live accel/gyro readouts plus a bubble level for the onboard
 * BMI270 (Cardputer ADV).  Only compiled on boards that carry the sensor; see
 * src/modules/imu/imu.h.
 */
#if HAS_BMI270

void imu_app();

#endif

#endif
