/**
 * @file orientationFilter.h
 * @brief Common part of the Madgwick, Mahony and Kalman orientation filters.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/chrono.h>
#include <puara/utils/neutralPose.h>
#include <puara/utils/rotation.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace puara_gestures
{

/**
 * @class OrientationFilter
 * @brief Base class of the filters that turn IMU data into an orientation.
 *
 * @details
 * A gyroscope follows fast motion and drifts. An accelerometer at rest shows
 * which way is up, and a magnetometer shows where the magnetic north is, but
 * both are disturbed by motion or metal. Each filter first turns the
 * orientation with the gyroscope, then lets the two other sensors correct it.
 * The filters differ in the size of that correction:
 *
 * @li @ref MadgwickQuaternionFilter corrects at a constant speed.
 * @li @ref MahonyQuaternionFilter corrects in proportion to the error, and can
 *     learn the bias of the gyroscope.
 * @li @ref KalmanQuaternionFilter moves by a fraction of the error at each
 *     update.
 *
 * The three sensors have to use the same right-handed axes, with the
 * accelerometer positive on the axis that points up (+1 g on z for a device
 * that lies flat) and the gyroscope positive for counterclockwise turns seen
 * from the tip of the axis. Some IMU chips use other axes for one of their
 * sensors, so check their datasheet.
 *
 * The resulting quaternion rotates device coordinates into a room where z
 * points up and x points to the magnetic north. Without a magnetometer the
 * direction of x is arbitrary and drifts.
 *
 * Two calibrations change what the filter returns, without disturbing its
 * calculations. `tare()` makes the current pose level, for a sensor mounted at
 * an angle. `center()` makes the current heading 0.
 *
 * @ingroup puara_gestures_utils
 */
class OrientationFilter
{
public:
  /** @brief Orientation of the sensor, before the calibrations (see `getQuaternion()`). */
  Quaternion quaternion{};
  /** @brief Time of the last update, in microseconds (0 before the first one). */
  uint64_t lastUpdateMicros = 0;

  /** @brief Pose that reads as level, set by `tare()`. Assign `{}` to remove it. */
  utils::NeutralPose neutral;
  /**
   * @brief Heading that reads as 0, set by `center()`. In radians,
   * counterclockwise seen from above.
   */
  double frontHeading = 0.0;

  OrientationFilter() = default;
  OrientationFilter(const OrientationFilter&) = default;
  OrientationFilter& operator=(const OrientationFilter&) = default;
  virtual ~OrientationFilter() = default;

  /**
   * @brief Return to the identity orientation and forget the last time, so the
   * next update only stores the time. The configuration and the neutral pose
   * stay. The heading of `center()` goes back to 0.
   */
  virtual void reset()
  {
    quaternion = {};
    lastUpdateMicros = 0;
    frontHeading = 0.0;
    started = false;
  }

  /**
   * @brief Set the orientation from one accelerometer and magnetometer sample.
   *
   * A filter starts at the identity and turns towards the real orientation at
   * the speed of its gain, which can take several seconds. It can also stay
   * upside down, see `error()`. Call this function once, with the device at
   * rest, to start from the real orientation.
   *
   * @param imu Sample whose gyroscope is ignored. Without a magnetometer
   *        reading (0, 0, 0), the heading starts anywhere.
   * @return False when the accelerometer reads (0, 0, 0).
   */
  bool startFrom(const Imu9Axis& imu)
  {
    if(isZero(imu.accl))
    {
      return false;
    }
    quaternion = rotation_math::orientationFrom(imu.accl, imu.magn);
    started = true;
    return true;
  }

  /**
   * @brief Fuse one IMU sample, timed with the library clock.
   * @param imu Accelerometer, gyroscope and magnetometer readings. The
   *        accelerometer and magnetometer may use any unit, because the filter
   *        only uses their directions. A magnetometer reading of (0, 0, 0)
   *        means that the device has none. With an accelerometer reading of
   *        (0, 0, 0), the filter follows the gyroscope alone.
   * @param gyroDegrees True when the gyroscope reads degrees per second,
   *        false for radians per second.
   * @return False on the first call (which only stores the time) and when no
   *         time has passed, true when the orientation was updated.
   */
  bool update(const Imu9Axis& imu, bool gyroDegrees = false)
  {
    return updateWithTimestamp(imu, utils::getCurrentTimeMicroseconds(), gyroDegrees);
  }

  /**
   * @brief Same as `update()`, with an explicit time in microseconds, for tests
   * and recorded data. A time of 0 is refused. When the time goes back (a
   * recording that loops), the call only stores the time.
   */
  bool updateWithTimestamp(
      const Imu9Axis& imu, uint64_t currentMicros, bool gyroDegrees = false)
  {
    if(currentMicros == 0)
    {
      return false;
    }
    const uint64_t previousMicros = lastUpdateMicros;
    lastUpdateMicros = currentMicros;
    if(previousMicros == 0 || currentMicros <= previousMicros)
    {
      return false;
    }
    const double seconds = static_cast<double>(currentMicros - previousMicros) * 1.0e-6;
    return updateWithPeriod(imu, seconds, gyroDegrees);
  }

  /**
   * @brief Same as `update()`, with the time since the previous sample in
   * seconds. A period of 0 or less is refused.
   *
   * The gyroscope says nothing about the movement during a pause. After more
   * than 0.25 seconds, the orientation therefore comes from the accelerometer
   * and the magnetometer, and it keeps its heading without a magnetometer.
   */
  bool updateWithPeriod(const Imu9Axis& imu, double seconds, bool gyroDegrees = false)
  {
    if(seconds <= 0.0)
    {
      return false;
    }
    if(seconds > longestStep)
    {
      if(!isZero(imu.accl))
      {
        quaternion = rotation_math::orientationFrom(imu.accl, imu.magn, quaternion);
      }
      return true;
    }
    const Coord3D rate
        = gyroDegrees ? rotation_math::scale(imu.gyro, rotation_math::deg) : imu.gyro;
    quaternion = rotation_math::integrate(quaternion, rate, seconds);
    if(!isZero(imu.accl))
    {
      correct(imu.accl, imu.magn, seconds);
    }
    return true;
  }

  /**
   * @brief Same as `updateWithPeriod()`, except that the first sample sets the
   * orientation (see `startFrom()`).
   */
  bool startOrUpdate(const Imu9Axis& imu, double seconds, bool gyroDegrees = false)
  {
    return started ? updateWithPeriod(imu, seconds, gyroDegrees) : startFrom(imu);
  }

  /**
   * @brief Declare that the device is level in its current pose.
   *
   * It corrects a sensor mounted at an angle, or sets the rest pose of the
   * performer. The correction follows the device when it turns. Hold the device
   * still, and call it before `center()`, because it can change the heading.
   * @see utils::NeutralPose
   */
  void tare() { neutral.setLevel(seenByDevice({0.0, 0.0, 1.0})); }

  /**
   * @brief Declare that the device faces the front: its heading becomes 0.
   *
   * The heading is the direction of the X axis, seen from above, so X has to be
   * far from vertical. Without a magnetometer the heading drifts, and calling
   * this function again corrects it.
   */
  void center()
  {
    const Coord3D front = rotation_math::rotate(neutral.apply(quaternion), {1.0, 0.0, 0.0});
    frontHeading = std::atan2(front.y, front.x);
  }

  /**
   * @brief Current orientation as a unit quaternion (w, x, y, z), with the
   * calibrations of `tare()` and `center()`.
   *
   * It rotates device coordinates into the room described above. See the
   * section on sensor fusion filters in docs/pointer.md before feeding it to
   * @ref Pointer.
   */
  Quaternion getQuaternion() const
  {
    return rotation_math::multiply(
        rotation_math::axisAngle({0.0, 0.0, 1.0}, -frontHeading),
        neutral.apply(quaternion));
  }

  /**
   * @brief Direction of up, in device coordinates (unit vector). It is
   * (0, 0, 1) in the pose of `tare()`.
   */
  Coord3D up() const { return neutral.apply(seenByDevice({0.0, 0.0, 1.0})); }

  /**
   * @brief Orientation as roll (about X), pitch (about Y) and yaw (about Z),
   * in radians, from `getQuaternion()` (Z-Y-X order).
   *
   * They are 0 for a device that lies flat and grow in the direction of the
   * right-hand rule. @ref Roll and @ref Tilt use other conventions: this roll is
   * PI/2 minus `Roll::roll()`, and this pitch is the opposite of
   * `Tilt::tilt()`.
   */
  void getEulerRadians(double& roll, double& pitch, double& yaw) const
  {
    const auto [w, x, y, z] = getQuaternion();
    roll = std::atan2(2.0 * (w * x + y * z), 1.0 - 2.0 * (x * x + y * y));
    pitch = std::asin(std::clamp(2.0 * (w * y - z * x), -1.0, 1.0));
    yaw = std::atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z));
  }

  /** @brief Same as `getEulerRadians()`, in degrees. */
  void getEulerDegrees(double& roll, double& pitch, double& yaw) const
  {
    getEulerRadians(roll, pitch, yaw);
    roll /= rotation_math::deg;
    pitch /= rotation_math::deg;
    yaw /= rotation_math::deg;
  }

protected:
  /**
   * @brief Bring `quaternion` closer to the accelerometer and the magnetometer.
   *
   * The gyroscope has already turned `quaternion` to the time of the sample.
   * @param accl Accelerometer reading, different from (0, 0, 0).
   * @param magn Magnetometer reading, (0, 0, 0) without a magnetometer.
   * @param seconds Time since the previous sample, above 0.
   */
  virtual void correct(const Coord3D& accl, const Coord3D& magn, double seconds) = 0;

  static bool isZero(const Coord3D& v) { return v.x == 0.0 && v.y == 0.0 && v.z == 0.0; }

  /** @brief A room direction, in the axes of the sensor. */
  Coord3D seenByDevice(const Coord3D& room) const
  {
    return rotation_math::rotate(rotation_math::conjugate(quaternion), room);
  }

  /**
   * @brief Small turn that would bring the orientation closer to the
   * accelerometer and the magnetometer, about the device axes.
   *
   * The cross product of a measured direction and the direction the filter
   * expects is the axis of the missing turn, and its length is the sine of the
   * angle. It is 0 for two opposite directions, so a filter that starts upside
   * down needs `startFrom()`. The magnetic field also points up or down, so the expected field
   * keeps the slope of the measured one and turns to the north.
   */
  Coord3D error(const Coord3D& accl, const Coord3D& magn) const
  {
    using namespace rotation_math;
    const Coord3D gravityError = cross(normalize(accl), seenByDevice({0.0, 0.0, 1.0}));
    if(isZero(magn))
    {
      return gravityError;
    }
    const Coord3D measured = normalize(magn);
    const Coord3D field = rotate(quaternion, measured);
    const Coord3D expected = seenByDevice({std::hypot(field.x, field.y), 0.0, field.z});
    return add(gravityError, cross(measured, expected));
  }

private:
  /** Longest time between two samples that the gyroscope can bridge, in seconds. */
  static constexpr double longestStep = 0.25;

  bool started = false;
};
}
