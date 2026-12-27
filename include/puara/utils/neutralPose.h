/**
 * @file neutralPose.h
 * @brief Correction of a sensor that is mounted at an angle in an instrument.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/rotation.h>

namespace puara_gestures::utils
{

/**
 * @class NeutralPose
 * @brief Turns the axes of a sensor into those of the instrument that holds it.
 *
 * @details The orientation descriptors read level when the sensor lies flat
 * with its X axis to the front. A sensor inside an instrument is often mounted
 * at an angle, and performers hold instruments at an angle too. `setLevel()`
 * learns which pose is the level one, and `apply()` corrects the readings.
 *
 * The correction is a rotation, so it stays right when the instrument tilts far
 * from its level pose or turns around. Subtracting the angles of the level pose
 * from the results only works close to that pose.
 *
 * Gravity shows which way is up, and says nothing about the front. After
 * `setLevel()`, the front of the instrument is the side to which the X axis of
 * the sensor points, seen from above. If the sensor is also turned to a side,
 * or upright, raise the front of the instrument and call `setFront()`.
 *
 * @ref Tilt, @ref Roll, @ref Tilt_Roll, @ref Heading and
 * @ref OrientationFilter contain a neutral pose, which their `tare()` sets. Use
 * this class to set the front as well, and copy it into them:
 * @code{.cpp}
 * puara_gestures::utils::NeutralPose mounting;
 *
 * // The instrument lies flat, at rest.
 * mounting.setLevel(readAccel());
 * // Its front is raised by 30 degrees or so.
 * mounting.setFront(readAccel());
 *
 * tilt.orientation.neutral = mounting;
 * heading.neutral = mounting;
 * @endcode
 *
 * To restore a calibration after a restart, save the members `rotation` and
 * `front`.
 *
 * @ingroup puara_gestures_utils
 */
class NeutralPose
{
public:
  /** @brief Rotation from the axes of the sensor to those of the instrument. */
  Quaternion rotation{};
  /** @brief Axis of the sensor that points to the front of the instrument. */
  Coord3D front{1.0, 0.0, 0.0};

  /**
   * @brief Declare that the instrument is level.
   *
   * When `front` is within 10 degrees of vertical, the instrument has another,
   * arbitrary front until `setFront()`.
   * @param up Direction of up in the axes of the sensor, such as a reading of
   *        the accelerometer at rest. Its length does not matter.
   * @return False when `up` is (0, 0, 0), which changes nothing.
   */
  bool setLevel(const Coord3D& up)
  {
    using namespace rotation_math;
    const Coord3D level = normalize(up);
    if(norm(level) == 0.0)
    {
      return false;
    }
    const bool hasFront = norm(horizontalPart(normalize(front), level)) > smallestSlope;
    rotation = orientationFrom(level, hasFront ? front : Coord3D{});
    return true;
  }

  /**
   * @brief Declare that the front of the instrument is raised.
   *
   * Call `setLevel()` first. Between the two calls, raise the front without
   * leaning the instrument to a side. 30 degrees is a good angle.
   * @param up Direction of up in the axes of the sensor, as in `setLevel()`.
   * @return False when the instrument is within 10 degrees of its level pose or
   *         upside down, which changes nothing.
   */
  bool setFront(const Coord3D& up)
  {
    using namespace rotation_math;
    const Coord3D level = rotate(conjugate(rotation), {0.0, 0.0, 1.0});
    // Raising the front brings it closer to up.
    const Coord3D raised = horizontalPart(normalize(up), level);
    if(norm(raised) <= smallestSlope)
    {
      return false;
    }
    front = normalize(raised);
    rotation = orientationFrom(level, front);
    return true;
  }

  /** @brief A vector measured by the sensor, in the axes of the instrument. */
  Coord3D apply(const Coord3D& reading) const
  {
    return rotation_math::rotate(rotation, reading);
  }

  /**
   * @brief Orientation of the instrument.
   * @param sensor Orientation of the sensor (rotation from its axes to the room).
   */
  Quaternion apply(const Quaternion& sensor) const
  {
    return rotation_math::multiply(sensor, rotation_math::conjugate(rotation));
  }

private:
  /** Sine of 10 degrees. Below it, noise has too much influence on the front. */
  static constexpr double smallestSlope = 0.17;

  /** The part of `v` that is horizontal when the unit vector `up` points up. */
  static Coord3D horizontalPart(const Coord3D& v, const Coord3D& up)
  {
    using namespace rotation_math;
    return sub(v, scale(up, dot(v, up)));
  }
};
}
