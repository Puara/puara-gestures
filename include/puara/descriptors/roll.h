/**
* @file roll.h
* @brief Roll angle of a device, from its accelerometer and gyroscope.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2024) - https://www.edumeneses.com
* @author Maggie Needham (2024)
*/
#pragma once

#include <puara/structs.h>
#include <puara/utils.h>

#include <cmath>

namespace puara_gestures
{

/**
 * @class Roll
 * @brief Roll angle of a device, from its accelerometer and gyroscope.
 *
 * @details Roll is the angle between the device's Y axis and up, measured
 * around its X axis: 0 with Y up, PI/2 with Z up (lying flat), and
 * -PI/2 with Z down. A turn that follows the right-hand rule about X lowers it.
 * At rest, @ref Tilt_Roll gives the same angle.
 *
 * A @ref MahonyQuaternionFilter follows fast turns with the gyroscope and
 * corrects it with the accelerometer, so accelerations of the hand move the
 * angle much less than with an accelerometer alone. @ref OrientationFilter
 * describes the axes the sensors have to use. For a sensor mounted at an angle,
 * see `tare()`.
 *
 * The class also has helpers that unwrap, smooth and wrap the angle.
 *
 * Example:
 * @code{.cpp}
 * #include <puara/descriptors/roll.h>
 *
 * puara_gestures::Coord3D accel{0.0, 0.0, 1.0};
 * puara_gestures::Coord3D gyro{0.0, 0.0, 0.0};
 * puara_gestures::Roll roll;
 *
 * double value = roll.roll(accel, gyro, 0.01);
 * double smoothValue = roll.smooth(value);
 * @endcode
 *
 * @ingroup puara_gestures_descriptors
 */
class Roll
{
public:
  /**
   * @brief Filter that `roll()` feeds. `orientation.quaternion` holds the whole
   * orientation, with a heading that drifts.
   */
  MahonyQuaternionFilter orientation{1.0, 0.1};
  /** @brief Removes the jumps of the roll angle, used by `unwrap()` (range [-PI, PI] by default). */
  utils::Unwrap unwrapper;
  /** @brief Moving average used by `smooth()` (50 samples by default). */
  utils::Smooth smoother;
  /** @brief Wraps a value into a range, used by `wrap()` ([0, 2*PI] by default). */
  utils::Wrap wrapper;

  /**
   * @brief Default construct a Roll detector.
   *
   * The default constructor configures unwrap to [-PI, PI], smoothing over 50
   * samples, and wrapping to the range [0, 2*PI].
   */
  Roll()
      : unwrapper(-M_PI, M_PI)
      , smoother(50)
      , wrapper{0, 2 * M_PI}
  {
  }

  /**
   * @brief Construct a Roll detector with custom smoothing.
   *
   * @param smoothValue Number of previous values that the smoother averages.
   */
  explicit Roll(double smoothValue)
      : unwrapper(-M_PI, M_PI)
      , smoother(smoothValue)
      , wrapper{0, 2 * M_PI}
  {
  }

  /**
   * @brief Construct a Roll detector with custom wrapping range.
   *
   * @param wrapMin Minimum value of the output wrap range.
   * @param wrapMax Maximum value of the output wrap range.
   */
  Roll(double wrapMin, double wrapMax)
      : unwrapper(-M_PI, M_PI)
      , smoother(50)
      , wrapper{wrapMin, wrapMax}
  {
  }

  /**
   * @brief Construct a Roll detector with custom smoothing and wrap range.
   *
   * @param smoothValue Number of previous values that the smoother averages.
   * @param wrapMin Minimum value of the output wrap range.
   * @param wrapMax Maximum value of the output wrap range.
   */
  Roll(double smoothValue, double wrapMin, double wrapMax)
      : unwrapper(-M_PI, M_PI)
      , smoother(smoothValue)
      , wrapper{wrapMin, wrapMax}
  {
  }

  /**
   * @brief Calculate the current roll angle from IMU data.
   *
   * The first sample, and the first one after a pause of more than 0.25
   * seconds, set the angle from the accelerometer.
   * @param accel Accelerometer values, in any unit.
   * @param gyro Gyroscope values in degrees per second.
   * @param period_sec Time since the previous sample in seconds.
   * @return Roll angle in radians, in the range [-PI, PI].
   */
  double roll(Coord3D accel, Coord3D gyro, double period_sec)
  {
    orientation.startOrUpdate({accel, gyro, {}}, period_sec, true);
    const Coord3D up = orientation.up();
    return std::atan2(up.z, up.y);
  }

  /**
   * @brief Same as `roll(accel, gyro, period_sec)`, for code that also passes
   * the magnetometer.
   *
   * Gravity alone decides the roll, so the magnetometer reading is not used.
   */
  double roll(Coord3D accel, Coord3D gyro, Coord3D /*mag*/, double period_sec)
  {
    return roll(accel, gyro, period_sec);
  }

  /**
   * @brief Make the current pose the level one: the roll becomes PI/2, as for a
   * device that lies flat.
   *
   * The next call of `roll()` applies it. Hold the device still. The pose is in
   * `orientation.neutral`, which `reset()` keeps.
   * @see utils::NeutralPose
   */
  void tare() { orientation.tare(); }

  /**
   * @brief Unwrap a roll value to avoid discontinuities.
   *
   * This is useful when consecutive roll values should appear as a continuous
   * increase or decrease instead of jumping at the wrap boundary.
   *
   * @param reading Roll value to unwrap.
   * @return Unwrapped roll value.
   */
  double unwrap(double reading) { return unwrapper.unwrap(reading); }

  /**
   * @brief Smooth a roll value by averaging recent samples.
   *
   * The default smooth window is 50 samples.
   * @param reading Roll value to smooth.
   * @return Smoothed roll value.
   */
  double smooth(double reading) { return smoother.smooth(reading); }

  /**
   * @brief Wrap a roll value into the configured range.
   *
   * The default wrapping range is [0, 2 * PI].
   * @param reading Roll value to wrap.
   * @return Wrapped roll value.
   */
  double wrap(double reading) { return wrapper.wrap(reading); }

  /**
   * @brief Reset unwrap state.
   *
   * Clears the internal unwrapping history so subsequent values are treated
   * as a new sequence.
   */
  void clear_unwrap() { unwrapper.clear(); }

  /**
   * @brief Clear the smoothing history.
   *
   * After this call, the smoother starts fresh without previously accumulated values.
   */
  void clear_smooth() { smoother.clear(); }

  /**
   * @brief Forget the orientation, the unwrapping and the smoothing history.
   * The next sample sets the angle again.
   */
  void reset()
  {
    orientation.reset();
    clear_unwrap();
    clear_smooth();
  }
};
}
