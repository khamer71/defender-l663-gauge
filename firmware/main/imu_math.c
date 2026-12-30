#include "imu_math.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void imu_quat_to_attitude(float qi, float qj, float qk, float qr,
                          uint8_t accuracy, imu_attitude_t *out) {
    if (!out) return;
    float norm = sqrtf(qi * qi + qj * qj + qk * qk + qr * qr);
    if (!isfinite(norm) || norm < 1e-6f) {
        out->pitch_deg = 0.0f;
        out->roll_deg = 0.0f;
        out->heading_deg = 0.0f;
        out->accuracy = 0;
        return;
    }
    float x = qi / norm;
    float y = qj / norm;
    float z = qk / norm;
    float w = qr / norm;

    const float rad2deg = 180.0f / (float)M_PI;

    /* ENU intrinsic Tait-Bryan Z-X-Y conversion (BNO085 default: +X East, +Y North, +Z Up;
       R = R_z(psi) * R_x(pitch) * R_y(roll); board mounted upright facing forward along +Y):
       Pitch = rotation around +X (+ nose up), Roll = rotation around +Y (+ right tilt). */
    float sinp = 2.0f * (w * x + y * z);
    if (sinp >  1.0f) sinp =  1.0f;
    if (sinp < -1.0f) sinp = -1.0f;
    out->pitch_deg = asinf(sinp) * rad2deg;

    float sinr_cosp = 2.0f * (w * y - z * x);
    float cosr_cosp = 1.0f - 2.0f * (x * x + y * y);
    out->roll_deg = atan2f(sinr_cosp, cosr_cosp) * rad2deg;

    /* Yaw CCW from North (+Y) -> Compass Heading CW from North.
       R_01 = -sin(psi)*cos(pitch) = 2*(x*y - w*z) => sin(psi)*cos(pitch) = 2*(w*z - x*y). */
    float siny_cosp = 2.0f * (w * z - x * y);
    float cosy_cosp = 1.0f - 2.0f * (x * x + z * z);
    float yaw_ccw_deg = atan2f(siny_cosp, cosy_cosp) * rad2deg;
    float hdg = fmodf(-yaw_ccw_deg, 360.0f);
    if (hdg < 0.0f) hdg += 360.0f;
    if (hdg >= 360.0f) hdg = 0.0f;
    out->heading_deg = hdg;
    out->accuracy = accuracy & 0x03;
}

static int16_t read_le16(const uint8_t *p) {
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

bool imu_parse_bno085_rotvec_report(const uint8_t *report, uint16_t len, imu_attitude_t *out) {
    if (!report || !out || len < 12) return false;
    if (report[0] != 0x05) return false; /* SH-2 Rotation Vector report ID */

    uint8_t status = report[2] & 0x03;
    const float q14 = 1.0f / 16384.0f;
    float qi = (float)read_le16(&report[4])  * q14;
    float qj = (float)read_le16(&report[6])  * q14;
    float qk = (float)read_le16(&report[8])  * q14;
    float qr = (float)read_le16(&report[10]) * q14;
    imu_quat_to_attitude(qi, qj, qk, qr, status, out);
    return true;
}
