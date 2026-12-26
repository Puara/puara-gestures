/**
 * @file kalmanQuaternion.h
 * @brief Simplified Kalman-style orientation filter for IMU data.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 */
#pragma once

#include <puara/utils/orientationFilter.h>

namespace puara_gestures
{

/**
 * @class KalmanQuaternionFilter
 * @brief Orientation filter that moves by a fraction of the error at each
 * update.
 *
 * @details
 * The filter predicts the orientation from the gyroscope, computes a second
 * orientation from the accelerometer and the magnetometer, and moves from the
 * first towards the second by a constant fraction (the gain of a Kalman filter
 * whose two uncertainties never change). Without a magnetometer, the second
 * orientation takes its heading from the prediction.
 *
 * The correction happens once per update, so its speed grows with the update
 * rate. Set the two uncertainties for the rate of your sensor.
 *
 * @ref OrientationFilter describes the axes, the units and the functions that
 * the three filters share.
 *
 * Example:
 * @code{.cpp}
 *   #include <puara/utils/kalmanQuaternion.h>
 *
 *   puara_gestures::KalmanQuaternionFilter filter(0.001, 0.01);
 *
 *   void loop() {
 *       puara_gestures::Imu9Axis imu{
 *           {0.0, 0.0, 9.81},   // accel x/y/z
 *           {1.0, 2.0, 3.0},    // gyro x/y/z
 *           {0.3, 0.0, -0.5}    // mag x/y/z
 *       };
 *       if (filter.update(imu, true)) { // gyro in degrees per second
 *           double roll, pitch, yaw;
 *           filter.getEulerDegrees(roll, pitch, yaw);
 *       }
 *   }
 * @endcode
 *
 * @ingroup puara_gestures_utils
 */
class KalmanQuaternionFilter : public OrientationFilter
{
public:
  /**
   * @brief Uncertainty of the gyroscope prediction (default 0.001).
   *
   * At each update the filter covers the fraction
   * `processNoise / (processNoise + measurementNoise)` of the error.
   */
  double processNoise;
  /**
   * @brief Uncertainty of the accelerometer and magnetometer estimate
   * (default 0.01). Higher values trust the gyroscope more.
   */
  double measurementNoise;

  /**
   * @brief Construct a filter at the identity orientation.
   *
   * Negative values become 0, and a sum of 0 sets `measurementNoise` to 1e-6.
   * @param processNoise_ See `processNoise`.
   * @param measurementNoise_ See `measurementNoise`.
   */
  explicit KalmanQuaternionFilter(
      double processNoise_ = 0.001, double measurementNoise_ = 0.01)
      : processNoise(std::max(0.0, processNoise_))
      , measurementNoise(std::max(0.0, measurementNoise_))
  {
    if(processNoise + measurementNoise <= 0.0)
    {
      measurementNoise = 1e-6;
    }
  }

protected:
  void correct(const Coord3D& accl, const Coord3D& magn, double /*seconds*/) override
  {
    const double gain
        = std::clamp(processNoise / (processNoise + measurementNoise), 0.0, 1.0);
    const Quaternion measured = rotation_math::orientationFrom(accl, magn, quaternion);
    quaternion = rotation_math::slerp(quaternion, measured, gain);
  }
};
}
