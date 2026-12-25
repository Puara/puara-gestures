/**
 * @file madgwickQuaternion.h
 * @brief Madgwick orientation filter for IMU data.
 * @see https://github.com/Puara/puara-gestures
 * @see S. Madgwick, "An efficient orientation filter for inertial and
 * inertial/magnetic sensor arrays", 2010
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 */
#pragma once

#include <puara/utils/orientationFilter.h>

namespace puara_gestures
{

/**
 * @class MadgwickQuaternionFilter
 * @brief Orientation filter that corrects the gyroscope at a constant speed.
 *
 * @details
 * The accelerometer and the magnetometer turn the orientation towards their
 * own estimate by `2 * beta` radians per second, however large the error is.
 * A disturbance therefore moves the output slowly. A gyroscope whose bias is
 * larger than that speed makes the output drift, so calibrate the gyroscope
 * first (see @ref utils::GyroCalibration) or raise `beta`.
 *
 * @ref OrientationFilter describes the axes, the units and the functions that
 * the three filters share.
 *
 * Example:
 * @code{.cpp}
 *   #include <puara/utils/madgwickQuaternion.h>
 *
 *   puara_gestures::MadgwickQuaternionFilter filter(0.1);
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
class MadgwickQuaternionFilter : public OrientationFilter
{
public:
  /**
   * @brief Fusion gain (default 0.1), half the speed of the correction in
   * radians per second. Larger values correct the gyroscope drift faster, and
   * smaller values give a smoother output.
   */
  double beta;

  /**
   * @brief Construct a filter at the identity orientation.
   * @param beta_ Fusion gain (see `beta`).
   */
  explicit MadgwickQuaternionFilter(double beta_ = 0.1)
      : beta(beta_)
  {
  }

protected:
  void correct(const Coord3D& accl, const Coord3D& magn, double seconds) override
  {
    using namespace rotation_math;
    const Coord3D direction = normalize(error(accl, magn));
    quaternion = integrate(quaternion, scale(direction, 2.0 * beta), seconds);
  }
};
}
