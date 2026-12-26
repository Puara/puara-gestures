/**
* @file tilt.h
* @brief Tilt (pitch) angle of a device, from its accelerometer and gyroscope.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2024) - https://www.edumeneses.com
*/
#pragma once

#include <puara/structs.h>
#include <puara/utils.h>

#include <cmath>

namespace puara_gestures
{

/**
 * @class Tilt
 * @brief Tilt (pitch) angle of a device, from its accelerometer and gyroscope.
 *
 * @details Tilt is the elevation of the device's X axis: 0 when X is
 * horizontal, PI/2 when it points up, and -PI/2 when it points down. At rest,
 * @ref Tilt_Roll gives the same angle.
 *
 * A @ref MahonyQuaternionFilter follows fast turns with the gyroscope and
 * corrects it with the accelerometer, so accelerations of the hand move the
 * angle much less than with an accelerometer alone. @ref OrientationFilter
 * describes the axes the sensors have to use. For a sensor mounted at an angle,
 * see `tare()`.
 *
 * Example:
 * @code{.cpp}
 * #include <puara/descriptors/tilt.h>
 *
 * puara_gestures::Coord3D accel{0.0, 0.0, 1.0};
 * puara_gestures::Coord3D gyro{0.0, 0.0, 0.0};
 * puara_gestures::Tilt tilt;
 *
 * void setup() {
 *   // sensor and serial initialization
 * }
 *
 * void loop() {
 *   // Read your IMU sensors into accel and gyro
 *   double period = 0.01; // seconds since last sample
 *   double tiltValue = tilt.tilt(accel, gyro, period);
 *   Serial.print("tilt=");
 *   Serial.println(tiltValue);
 * }
 * @endcode
 *
 * @ingroup puara_gestures_descriptors
 */
class Tilt : public utils::Smooth
{
public:
  /**
   * @brief Filter that `tilt()` feeds. `orientation.quaternion` holds the whole
   * orientation, with a heading that drifts.
   */
  MahonyQuaternionFilter orientation{1.0, 0.1};

  using utils::Smooth::Smooth;

  /**
   * @brief Calculates tilt (aka "pitch") measurement.
   *
   * The first sample, and the first one after a pause of more than 0.25
   * seconds, set the angle from the accelerometer.
   *
   * @param accel Accelerometer vector, in any unit.
   * @param gyro Gyroscope vector in degrees per second.
   * @param period_sec Time elapsed since the previous sample, in seconds.
   * @return Tilt value in radians, in the range [-PI/2, PI/2].
   */
  double tilt(Coord3D accel, Coord3D gyro, double period_sec)
  {
    orientation.startOrUpdate({accel, gyro, {}}, period_sec, true);
    const Coord3D up = orientation.up();
    return std::atan2(up.x, std::hypot(up.y, up.z));
  }

  /**
   * @brief Same as `tilt(accel, gyro, period_sec)`, for code that also passes
   * the magnetometer.
   *
   * Gravity alone decides the tilt, so the magnetometer reading is not used.
   */
  double tilt(Coord3D accel, Coord3D gyro, Coord3D /*mag*/, double period_sec)
  {
    return tilt(accel, gyro, period_sec);
  }

  /**
   * @brief Make the current pose the level one: the tilt becomes 0.
   *
   * The next call of `tilt()` applies it. Hold the device still. The pose is in
   * `orientation.neutral`, which `reset()` keeps.
   * @see utils::NeutralPose
   */
  void tare() { orientation.tare(); }

  /**
   * @brief Clear the internal smoothing history.
   *
   * This resets any previously accumulated smoothing state inherited from
   * `utils::Smooth`.
   */
  void clear_smooth() { clear(); }

  /**
   * @brief Forget the orientation and the smoothing history. The next sample
   * sets the angle again.
   */
  void reset()
  {
    orientation.reset();
    clear_smooth();
  }
};
}

