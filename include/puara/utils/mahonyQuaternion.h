/**
 * @file mahonyQuaternion.h
 * @brief Mahony orientation filter for IMU data.
 * @see https://github.com/Puara/puara-gestures
 * @see R. Mahony, T. Hamel and J.-M. Pflimlin, "Nonlinear complementary filters
 * on the special orthogonal group", 2008
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 */
#pragma once

#include <puara/utils/orientationFilter.h>

namespace puara_gestures
{

/**
 * @class MahonyQuaternionFilter
 * @brief Orientation filter that corrects the gyroscope in proportion to the
 * error, and can learn the gyroscope bias.
 *
 * @details
 * The accelerometer and the magnetometer add a rotation rate that grows with
 * the error (the proportional gain Kp). With an integral gain Ki above 0, the
 * filter also accumulates the error, which removes a constant gyroscope bias
 * after some seconds. @ref Roll and @ref Tilt use this filter with Kp 1 and
 * Ki 0.1.
 *
 * @ref OrientationFilter describes the axes, the units and the functions that
 * the three filters share.
 *
 * Example:
 * @code{.cpp}
 *   #include <puara/utils/mahonyQuaternion.h>
 *
 *   puara_gestures::MahonyQuaternionFilter filter(1.0, 0.1);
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
class MahonyQuaternionFilter : public OrientationFilter
{
public:
  /**
   * @brief Twice the proportional gain Kp (default 2). Kp sets how fast the
   * accelerometer and magnetometer correct the orientation.
   */
  double twoKp;
  /**
   * @brief Twice the integral gain Ki (default 0). Ki corrects a slow
   * gyroscope bias over time.
   */
  double twoKi;

  /**
   * @brief Correction learned through Ki, in radians per second. It settles at
   * the opposite of the gyroscope bias.
   */
  Coord3D integralFB{};

  /**
   * @brief Construct a filter at the identity orientation.
   * @param kp Proportional gain.
   * @param ki Integral gain (0 disables the bias correction).
   */
  explicit MahonyQuaternionFilter(double kp = 1.0, double ki = 0.0)
      : twoKp(2.0 * kp)
      , twoKi(2.0 * ki)
  {
  }

  /**
   * @brief Return to the identity orientation, clear the learned bias and
   * forget the last time. The gains stay.
   */
  void reset() override
  {
    OrientationFilter::reset();
    integralFB = {};
  }

protected:
  void correct(const Coord3D& accl, const Coord3D& magn, double seconds) override
  {
    using namespace rotation_math;
    // error() gives the whole error and the paper uses half of it, hence 2 Kp
    // and 2 Ki. A small error therefore shrinks as exp(-2 Kp t).
    const Coord3D turn = error(accl, magn);
    integralFB
        = twoKi > 0.0 ? add(integralFB, scale(turn, twoKi * seconds)) : Coord3D{};
    quaternion
        = integrate(quaternion, add(scale(turn, twoKp), integralFB), seconds);
  }
};
}
