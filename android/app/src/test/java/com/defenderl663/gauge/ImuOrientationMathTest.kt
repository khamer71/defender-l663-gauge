package com.defenderl663.gauge

import org.junit.Assert.assertEquals
import org.junit.Test
import kotlin.math.cos
import kotlin.math.sin

class ImuOrientationMathTest {

    /**
     * Builds a synthetic device->ENU rotation matrix `inR = R_veh_world * R_dev_to_veh`
     * where `R_veh_world = Rz(-yaw) * Rx(pitch) * Ry(roll)` maps Vehicle [Right, Forward, Up] -> World ENU:
     *   - yawDeg:   0 = North, 90 = East, 180 = South, 270 = West
     *   - pitchDeg: + = Nose Up, - = Nose Down
     *   - rollDeg:  + = Right side down, - = Left side down
     */
    private fun synthDeviceMatrix(
        yawDeg: Double,
        pitchDeg: Double,
        rollDeg: Double,
        displayRotation: Int
    ): FloatArray {
        val y = Math.toRadians(-yawDeg)
        val p = Math.toRadians(pitchDeg)
        val r = Math.toRadians(rollDeg)

        val rz = arrayOf(
            doubleArrayOf(cos(y), -sin(y), 0.0),
            doubleArrayOf(sin(y), cos(y), 0.0),
            doubleArrayOf(0.0, 0.0, 1.0)
        )
        val rx = arrayOf(
            doubleArrayOf(1.0, 0.0, 0.0),
            doubleArrayOf(0.0, cos(p), -sin(p)),
            doubleArrayOf(0.0, sin(p), cos(p))
        )
        val ry = arrayOf(
            doubleArrayOf(cos(r), 0.0, sin(r)),
            doubleArrayOf(0.0, 1.0, 0.0),
            doubleArrayOf(-sin(r), 0.0, cos(r))
        )
        val rVeh = mul(mul(rz, rx), ry)

        // Device axes [x_d, y_d, z_d] expressed in Vehicle [Right, Forward, Up]
        val devInVeh = when (displayRotation) {
            ImuOrientationMath.ROTATION_270 -> arrayOf(
                doubleArrayOf(0.0, 1.0, 0.0),   // Right   = +y_d
                doubleArrayOf(0.0, 0.0, -1.0),  // Forward = -z_d
                doubleArrayOf(-1.0, 0.0, 0.0)   // Up      = -x_d
            )
            ImuOrientationMath.ROTATION_0 -> arrayOf(
                doubleArrayOf(1.0, 0.0, 0.0),   // Right   = +x_d
                doubleArrayOf(0.0, 0.0, -1.0),  // Forward = -z_d
                doubleArrayOf(0.0, 1.0, 0.0)    // Up      = +y_d
            )
            else -> arrayOf( // ROTATION_90
                doubleArrayOf(0.0, -1.0, 0.0),  // Right   = -y_d
                doubleArrayOf(0.0, 0.0, -1.0),  // Forward = -z_d
                doubleArrayOf(1.0, 0.0, 0.0)    // Up      = +x_d
            )
        }

        val inR = mul(rVeh, devInVeh)
        return floatArrayOf(
            inR[0][0].toFloat(), inR[0][1].toFloat(), inR[0][2].toFloat(),
            inR[1][0].toFloat(), inR[1][1].toFloat(), inR[1][2].toFloat(),
            inR[2][0].toFloat(), inR[2][1].toFloat(), inR[2][2].toFloat()
        )
    }

    private fun mul(a: Array<DoubleArray>, b: Array<DoubleArray>): Array<DoubleArray> {
        val out = Array(3) { DoubleArray(3) }
        for (i in 0..2) {
            for (j in 0..2) {
                out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j]
            }
        }
        return out
    }

    @Test
    fun levelNorthZeroPitchZeroRollInBothLandscapeOrientations() {
        for (rot in listOf(ImuOrientationMath.ROTATION_90, ImuOrientationMath.ROTATION_270, ImuOrientationMath.ROTATION_0)) {
            val att = ImuOrientationMath.extractAttitude(synthDeviceMatrix(0.0, 0.0, 0.0, rot), rot)
            assertEquals("rot=$rot heading", 0.0f, att.headingDeg, 0.1f)
            assertEquals("rot=$rot pitch", 0.0f, att.pitchDeg, 0.1f)
            assertEquals("rot=$rot roll", 0.0f, att.rollDeg, 0.1f)
        }
    }

    @Test
    fun headingsEastSouthWestMatchCompassConvention() {
        for (rot in listOf(ImuOrientationMath.ROTATION_90, ImuOrientationMath.ROTATION_270)) {
            for (yaw in listOf(90.0, 180.0, 270.0, 315.0)) {
                val att = ImuOrientationMath.extractAttitude(synthDeviceMatrix(yaw, 0.0, 0.0, rot), rot)
                assertEquals("rot=$rot yaw=$yaw", yaw.toFloat(), att.headingDeg, 0.1f)
                assertEquals(0.0f, att.pitchDeg, 0.1f)
                assertEquals(0.0f, att.rollDeg, 0.1f)
            }
        }
    }

    @Test
    fun pitchUpDownAndRollRightLeftSignsAreCorrectAndNotClampedAt45() {
        for (rot in listOf(ImuOrientationMath.ROTATION_90, ImuOrientationMath.ROTATION_270)) {
            // Steep nose-up climb (+24 deg) + right bank (+18 deg) heading East (90 deg)
            val climb = ImuOrientationMath.extractAttitude(synthDeviceMatrix(90.0, 24.0, 18.0, rot), rot)
            assertEquals("rot=$rot pitch up", 24.0f, climb.pitchDeg, 0.2f)
            assertEquals("rot=$rot roll right", 18.0f, climb.rollDeg, 0.2f)

            // Nose-down descent (-22 deg) + left tilt (-15 deg)
            val descent = ImuOrientationMath.extractAttitude(synthDeviceMatrix(180.0, -22.0, -15.0, rot), rot)
            assertEquals("rot=$rot pitch down", -22.0f, descent.pitchDeg, 0.2f)
            assertEquals("rot=$rot roll left", -15.0f, descent.rollDeg, 0.2f)

            // Angled dash mount (55 deg raw pitch before ZERO LEVEL tare) must NOT clip at 45 deg
            val angledMount = ImuOrientationMath.extractAttitude(synthDeviceMatrix(0.0, 55.0, 0.0, rot), rot)
            assertEquals("rot=$rot raw pitch > 45", 55.0f, angledMount.pitchDeg, 0.2f)
        }
    }
}
