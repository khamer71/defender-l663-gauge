package com.defenderl663.gauge

import android.annotation.SuppressLint
import android.content.Context
import android.hardware.Sensor
import android.hardware.SensorEvent
import android.hardware.SensorEventListener
import android.hardware.SensorManager
import android.location.GnssStatus
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.os.Looper
import android.view.Surface
import kotlin.math.abs

/**
 * Reads the Pixel's native Rotation Vector IMU (pitch, roll, magnetic compass + mag accuracy),
 * Ambient Light sensor (lux), and GPS receiver (speed, course, elevation, coords, satellites).
 * Remaps the IMU coordinate frame dynamically for upright landscape dash mounting.
 */
class VehicleSensorsManager(
    private val context: Context,
    private val getDisplayRotation: () -> Int,
    private val onSensorUpdated: () -> Unit
) : SensorEventListener, LocationListener {

    private val sensorManager = context.getSystemService(Context.SENSOR_SERVICE) as SensorManager
    private val locationManager = context.getSystemService(Context.LOCATION_SERVICE) as LocationManager

    private val rotVecSensor: Sensor? = sensorManager.getDefaultSensor(Sensor.TYPE_ROTATION_VECTOR)
    private val lightSensor: Sensor? = sensorManager.getDefaultSensor(Sensor.TYPE_LIGHT)

    private val rotMatrix = FloatArray(9)
    private val remappedMatrix = FloatArray(9)
    private val orientation = FloatArray(3)

    @Volatile var imuValid: Boolean = false
        private set
    @Volatile var pitchRawDeg: Float = 0f
        private set
    @Volatile var rollRawDeg: Float = 0f
        private set
    @Volatile var headingDeg: Float = 0f
        private set
    @Volatile var magCalLevel: Int = 0
        private set
    @Volatile var lux: Float = 450f
        private set

    @Volatile var gpsFixValid: Boolean = false
        private set
    @Volatile var gpsSatellites: Int = 0
        private set
    @Volatile var gpsSpeedMph: Float = 0f
        private set
    @Volatile var gpsHeadingDeg: Float = 0f
        private set
    @Volatile var elevFt: Float = 0f
        private set
    @Volatile var lat: Double = 37.7749
        private set
    @Volatile var lon: Double = -122.4194
        private set

    private var gnssRegistered = false

    private val gnssCallback = object : GnssStatus.Callback() {
        override fun onSatelliteStatusChanged(status: GnssStatus) {
            var used = 0
            for (i in 0 until status.satelliteCount) {
                if (status.usedInFix(i)) used++
            }
            gpsSatellites = used
            if (used < 3) {
                // Keep last fix valid until timeout, but update sat counter
                onSensorUpdated()
            }
        }
    }

    fun startSensors() {
        rotVecSensor?.let {
            sensorManager.registerListener(this, it, SensorManager.SENSOR_DELAY_UI)
        }
        lightSensor?.let {
            sensorManager.registerListener(this, it, SensorManager.SENSOR_DELAY_NORMAL)
        }
    }

    @SuppressLint("MissingPermission")
    fun startGps() {
        try {
            if (locationManager.isProviderEnabled(LocationManager.GPS_PROVIDER)) {
                locationManager.requestLocationUpdates(
                    LocationManager.GPS_PROVIDER,
                    500L,
                    0f,
                    this,
                    Looper.getMainLooper()
                )
            }
            if (!gnssRegistered) {
                locationManager.registerGnssStatusCallback(context.mainExecutor, gnssCallback)
                gnssRegistered = true
            }
        } catch (_: SecurityException) {
        } catch (_: Exception) {
        }
    }

    fun stopAll() {
        sensorManager.unregisterListener(this)
        try {
            locationManager.removeUpdates(this)
        } catch (_: Exception) {
        }
        if (gnssRegistered) {
            try {
                locationManager.unregisterGnssStatusCallback(gnssCallback)
            } catch (_: Exception) {
            }
            gnssRegistered = false
        }
    }

    override fun onSensorChanged(event: SensorEvent) {
        when (event.sensor.type) {
            Sensor.TYPE_ROTATION_VECTOR -> {
                SensorManager.getRotationMatrixFromVector(rotMatrix, event.values)
                // Remap for an upright landscape phone mounted facing the driver (rear camera forward):
                //   World +Y (forward) maps to device -Z (out the back toward the windshield),
                //   so azimuth points forward along the hood, pitch tilts nose up/down, roll tilts left/right.
                val rotation = getDisplayRotation()
                val mapped = when (rotation) {
                    Surface.ROTATION_270 -> SensorManager.remapCoordinateSystem(
                        rotMatrix,
                        SensorManager.AXIS_MINUS_Y,
                        SensorManager.AXIS_MINUS_Z,
                        remappedMatrix
                    )
                    else -> SensorManager.remapCoordinateSystem(
                        rotMatrix,
                        SensorManager.AXIS_Y,
                        SensorManager.AXIS_MINUS_Z,
                        remappedMatrix
                    )
                }
                if (mapped) {
                    SensorManager.getOrientation(remappedMatrix, orientation)
                    val azDeg = (Math.toDegrees(orientation[0].toDouble()).toFloat() + 360f) % 360f
                    val pitchDeg = -Math.toDegrees(orientation[1].toDouble()).toFloat()
                    val rollDeg = Math.toDegrees(orientation[2].toDouble()).toFloat()

                    headingDeg = azDeg
                    pitchRawDeg = pitchDeg.coerceIn(-45f, 45f)
                    rollRawDeg = rollDeg.coerceIn(-45f, 45f)
                    imuValid = true
                    onSensorUpdated()
                }
            }
            Sensor.TYPE_LIGHT -> {
                val v = event.values[0].coerceAtLeast(0f)
                if (abs(v - lux) > 2f) {
                    lux = v
                    onSensorUpdated()
                }
            }
        }
    }

    override fun onAccuracyChanged(sensor: Sensor, accuracy: Int) {
        if (sensor.type == Sensor.TYPE_ROTATION_VECTOR) {
            magCalLevel = accuracy.coerceIn(0, 3)
            onSensorUpdated()
        }
    }

    override fun onLocationChanged(location: Location) {
        gpsFixValid = true
        lat = location.latitude
        lon = location.longitude
        if (location.hasAltitude()) {
            elevFt = (location.altitude * 3.28084).toFloat()
        }
        if (location.hasSpeed()) {
            gpsSpeedMph = location.speed * 2.236936f
        }
        if (location.hasBearing()) {
            gpsHeadingDeg = (location.bearing + 360f) % 360f
        }
        onSensorUpdated()
    }
}
