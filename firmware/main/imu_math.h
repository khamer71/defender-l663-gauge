#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float pitch_deg;      /* + nose up, - nose down */
    float roll_deg;       /* + right tilt, - left tilt */
    float heading_deg;    /* 0..359.99 deg magnetic compass heading (0 = North, 90 = East) */
    uint8_t accuracy;     /* 0..3 BNO085 magnetometer/fusion accuracy */
} imu_attitude_t;

/* Converts a normalized BNO085 ENU quaternion (qi, qj, qk, qr) into vehicle
   Pitch, Roll, and Magnetic Compass Heading (0=N, 90=E, 180=S, 270=W). */
void imu_quat_to_attitude(float qi, float qj, float qk, float qr,
                          uint8_t accuracy, imu_attitude_t *out);

/* Parses a BNO085 SH-2 Rotation Vector report payload (report ID 0x05, >=12 bytes).
   Returns true if valid report ID 0x05 was decoded. */
bool imu_parse_bno085_rotvec_report(const uint8_t *report, uint16_t len, imu_attitude_t *out);

#ifdef __cplusplus
}
#endif
