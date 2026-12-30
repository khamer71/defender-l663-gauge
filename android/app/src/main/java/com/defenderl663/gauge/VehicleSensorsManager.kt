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
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import kotlin.math.abs

/**
 * Reads the Pixel's native Rotation Vector IMU (pitch, roll, magnetic compass),
 * Magnetometer calibration accuracy, Ambient Light sensor (lux), and GPS receiver
 * (speed, course, elevation, coords, satellites) with stale-fix eviction.
 */
class VehicleSensorsManager(
    private val context: Context,
    private val getDisplayRotation: () -> Int,
    private val onSensorUpdated: () -> Unit
) : SensorEventListener, LocationListener {

    companion object {
        private const val GPS_STALE_MS = 6_000L
        private const val GPS_WATCHDOG_INTERVAL_MS = 2_000L
    }

    private val sensorManager = context.getSystemService(Context.SENSOR_SERVICE) as SensorManager
    private val locationManager = context.getSystemService(Context.LOCATION_SERVICE) as LocationManager
    private val mainHandler = Handler(Looper.getMainLooper())

    private val rotVecSensor: Sensor? = sensorManager.getDefaultSensor(Sensor.TYPE_ROTATION_VECTOR)
    private val magSensor: Sensor? = sensorManager.getDefaultSensor(Sensor.TYPE_MAGNETIC_FIELD)
    private val lightSensor: Sensor? = sensorManager.getDefaultSensor(Sensor.TYPE_LIGHT)

    private val rotMatrix = FloatArray(9)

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

    @Volatile private var lastFixElapsedMs: Long = 0L
    private var sensorsRegistered = false
    private var gpsRegistered = false
    private var gnssRegistered = false

    private val gpsWatchdog = object : Runnable {
        override fun run() {
            if (gpsFixValid && (SystemClock.elapsedRealtime() - lastFixElapsedMs > GPS_STALE_MS)) {
                gpsFixValid = false
                gpsSpeedMph = 0f
                onSensorUpdated()
            }
            if (gpsRegistered) {
                mainHandler.postDelayed(this, GPS_WATCHDOG_INTERVAL_MS)
            }
        }
    }

    private val gnssCallback = object : GnssStatus.Callback() {
        override fun onSatelliteStatusChanged(status: GnssStatus) {
            var used = 0
            for (i in 0 until status.satelliteCount) {
                if (status.usedInFix(i)) used++
            }
            if (used != gpsSatellites) {
                gpsSatellites = used
                onSensorUpdated()
            }
        }
    }

    fun startSensors() {
        if (sensorsRegistered) return
        rotVecSensor?.let {
            sensorManager.registerListener(this, it, SensorManager.SENSOR_DELAY_UI)
        }
        magSensor?.let {
            sensorManager.registerListener(this, it, SensorManager.SENSOR_DELAY_NORMAL)
        }
        lightSensor?.let {
            sensorManager.registerListener(this, it, SensorManager.SENSOR_DELAY_NORMAL)
        }
        sensorsRegistered = true
    }

    @SuppressLint("MissingPermission")
    fun startGps() {
        if (gpsRegistered) return
        try {
            // Register unconditionally (even if Location is toggled ON later by user)
            locationManager.requestLocationUpdates(
                LocationManager.GPS_PROVIDER,
                500L,
                0f,
                this,
                Looper.getMainLooper()
            )
            gpsRegistered = true
            mainHandler.removeCallbacks(gpsWatchdog)
            mainHandler.postDelayed(gpsWatchdog, GPS_WATCHDOG_INTERVAL_MS)
        } catch (_: SecurityException) {
        } catch (_: Exception) {
        }
        if (!gnssRegistered) {
            try {
                locationManager.registerGnssStatusCallback(context.mainExecutor, gnssCallback)
                gnssRegistered = true
            } catch (_: SecurityException) {
            } catch (_: Exception) {
            }
        }
    }

    fun stopAll() {
        mainHandler.removeCallbacks(gpsWatchdog)
        if (sensorsRegistered) {
            sensorManager.unregisterListener(this)
            sensorsRegistered = false
        }
        if (gpsRegistered) {
            try {
                locationManager.removeUpdates(this)
            } catch (_: Exception) {
            }
            gpsRegistered = false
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
                val att = ImuOrientationMath.extractAttitude(rotMatrix, getDisplayRotation())
                headingDeg = att.headingDeg
                pitchRawDeg = att.pitchDeg
                rollRawDeg = att.rollDeg
                imuValid = true
                // Fallback accuracy if TYPE_MAGNETIC_FIELD is absent
                if (magSensor == null) {
                    magCalLevel = event.accuracy.coerceIn(0, 3)
                }
                onSensorUpdated()
            }
            Sensor.TYPE_MAGNETIC_FIELD -> {
                val acc = event.accuracy.coerceIn(0, 3)
                if (acc != magCalLevel) {
                    magCalLevel = acc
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
        if (sensor.type == Sensor.TYPE_MAGNETIC_FIELD ||
            (sensor.type == Sensor.TYPE_ROTATION_VECTOR && magSensor == null)
        ) {
            val acc = accuracy.coerceIn(0, 3)
            if (acc != magCalLevel) {
                magCalLevel = acc
                onSensorUpdated()
            }
        }
    }

    override fun onLocationChanged(location: Location) {
        lastFixElapsedMs = SystemClock.elapsedRealtime()
        gpsFixValid = true
        lat = location.latitude
        lon = location.longitude
        if (location.hasAltitude()) {
            elevFt = (location.altitude * 3.28084).toFloat()
        }
        gpsSpeedMph = if (location.hasSpeed()) location.speed * 2.236936f else 0f
        if (location.hasBearing()) {
            gpsHeadingDeg = (location.bearing + 360f) % 360f
        }
        onSensorUpdated()
    }

    override fun onProviderDisabled(provider: String) {
        if (provider == LocationManager.GPS_PROVIDER) {
            gpsFixValid = false
            gpsSpeedMph = 0f
            gpsSatellites = 0
            onSensorUpdated()
        }
    }
}
