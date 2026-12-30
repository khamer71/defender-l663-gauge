package com.defenderl663.gauge

import kotlin.math.asin
import kotlin.math.atan2

/**
 * Pure-Kotlin right-handed coordinate-system remap & vehicle Euler extraction for a Pixel
 * mounted upright facing the driver (rear camera pointing forward along the hood).
 *
 * Conventions matching AOSP SensorManager.remapCoordinateSystem + getOrientation:
 * - Input `rotMatrix` (3x3 row-major) maps device coordinates `(x_d, y_d, z_d)` to World ENU `(East, North, Up)`.
 * - Output vehicle frame `(Right, Forward, Up)` has `outR = I_3` when vehicle is level facing North:
 *   - `headingDeg` in `[0, 360)`: 0 = North, 90 = East, 180 = South, 270 = West
 *   - `pitchDeg` in `[-85, +85]`: positive = Nose Up, negative = Nose Down
 *   - `rollDeg` in `[-85, +85]`: positive = Right side down, negative = Left side down
 */
object ImuOrientationMath {

    const val ROTATION_0 = 0
    const val ROTATION_90 = 1
    const val ROTATION_180 = 2
    const val ROTATION_270 = 3

    data class VehicleAttitude(
        val headingDeg: Float,
        val pitchDeg: Float,
        val rollDeg: Float
    )

    /**
     * Remaps `inR` (device -> ENU) into `outR` (vehicle [Right, Forward, Up] -> ENU) for an
     * upright dashboard mount facing the driver:
     * - ROTATION_90  (earpiece left, USB-C right):
     *     +x_d = +Up (AXIS_Z), +y_d = -Right (AXIS_MINUS_X), +z_d = -Forward (AXIS_MINUS_Y)
     *     => outR[:,0] = -y_d, outR[:,1] = -z_d, outR[:,2] = +x_d
     * - ROTATION_270 (earpiece right, USB-C left):
     *     +x_d = -Up (AXIS_MINUS_Z), +y_d = +Right (AXIS_X), +z_d = -Forward (AXIS_MINUS_Y)
     *     => outR[:,0] = +y_d, outR[:,1] = -z_d, outR[:,2] = -x_d
     * - ROTATION_0   (upright portrait, earpiece top):
     *     +x_d = +Right (AXIS_X), +y_d = +Up (AXIS_Z), +z_d = -Forward (AXIS_MINUS_Y)
     *     => outR[:,0] = +x_d, outR[:,1] = -z_d, outR[:,2] = +y_d
     * - ROTATION_180 (upside-down portrait):
     *     +x_d = -Right (AXIS_MINUS_X), +y_d = -Up (AXIS_MINUS_Z), +z_d = -Forward (AXIS_MINUS_Y)
     *     => outR[:,0] = -x_d, outR[:,1] = -z_d, outR[:,2] = -y_d
     */
    fun remapForDashMount(inR: FloatArray, displayRotation: Int, outR: FloatArray) {
        require(inR.size >= 9 && outR.size >= 9) { "Rotation matrices must have at least 9 elements" }
        for (row in 0..2) {
            val o = row * 3
            val xd = inR[o]
            val yd = inR[o + 1]
            val zd = inR[o + 2]
            when (displayRotation) {
                ROTATION_270 -> {
                    outR[o] = yd
                    outR[o + 1] = -zd
                    outR[o + 2] = -xd
                }
                ROTATION_0 -> {
                    outR[o] = xd
                    outR[o + 1] = -zd
                    outR[o + 2] = yd
                }
                ROTATION_180 -> {
                    outR[o] = -xd
                    outR[o + 1] = -zd
                    outR[o + 2] = -yd
                }
                else -> { // ROTATION_90 (default landscape)
                    outR[o] = -yd
                    outR[o + 1] = -zd
                    outR[o + 2] = xd
                }
            }
        }
    }

    /**
     * Extracts heading, pitch (nose up +), and roll (right tilt +) from vehicle-frame `outR`
     * matching AOSP `SensorManager.getOrientation(outR)`:
     *   azimuth = atan2(R[1], R[4])
     *   pitch   = -asin(-R[7]) = asin(R[7])  (positive = Nose Up)
     *   roll    = atan2(-R[6], R[8])         (positive = Right side down)
     */
    fun extractAttitude(inR: FloatArray, displayRotation: Int): VehicleAttitude {
        val outR = FloatArray(9)
        remapForDashMount(inR, displayRotation, outR)

        val azRad = atan2(outR[1].toDouble(), outR[4].toDouble())
        val sinPitch = outR[7].toDouble().coerceIn(-1.0, 1.0)
        val pitchRad = asin(sinPitch)
        val rollRad = atan2(-outR[6].toDouble(), outR[8].toDouble())

        val headingDeg = ((Math.toDegrees(azRad).toFloat() % 360f) + 360f) % 360f
        val pitchDeg = Math.toDegrees(pitchRad).toFloat().coerceIn(-85f, 85f)
        val rollDeg = Math.toDegrees(rollRad).toFloat().coerceIn(-85f, 85f)
        return VehicleAttitude(headingDeg, pitchDeg, rollDeg)
    }
}
