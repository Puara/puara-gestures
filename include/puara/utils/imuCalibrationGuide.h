/**
 * @file imuCalibrationGuide.h
 * @brief Leads a performer through the calibration of an IMU, step by step.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/gyroCalibration.h>
#include <puara/utils/imuCalibration.h>
#include <puara/utils/neutralPose.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace puara_gestures::utils
{

/**
 * @class ImuCalibrationGuide
 * @brief Runs an @ref ImuCalibration from the first movement to the axes of the
 * instrument, and tells the performer what to do.
 *
 * @details The calibration has three steps:
 * @li `turning`: the performer turns the instrument slowly in every direction.
 *     This step ends by itself when the readings are good enough.
 * @li `level`: the instrument lies in its level pose, at rest. The performer
 *     says when it is ready, and the program calls `confirm()`.
 * @li `front`: the front of the instrument is raised by about 30 degrees, and
 *     the program calls `confirm()` again.
 *
 * The member `calibration` then corrects the readings in the axes of the
 * instrument (X to the front, Y to the left, and Z up), wherever the chip is and
 * however it is mounted.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::ImuCalibrationGuide guide;
 *
 * // when the performer presses a button:
 * if (guide.step == puara_gestures::utils::ImuCalibrationGuide::Step::idle)
 *   guide.start();
 * else
 *   guide.confirm();
 *
 * // on every reading, calibrated or not:
 * if (guide.update(readImu(), secondsSinceLastReading)) {
 *   Serial.println(guide.advice());      // what went wrong, or nothing
 *   Serial.println(guide.instruction()); // what to do now
 * }
 * @endcode
 *
 * @note Declare the guide as a global or a static variable, as explained in
 * @ref ImuCalibration. `update()` can take some tens of milliseconds on a
 * microcontroller when it tries a calibration, once per second at the end of the
 * first step.
 *
 * @ingroup puara_gestures_utils
 */
class ImuCalibrationGuide
{
public:
  /** @brief What the performer has to do now. */
  enum class Step
  {
    idle,    ///< Nothing. The calibration has not started, or it has failed.
    turning, ///< Turn the instrument slowly in every direction.
    level,   ///< Lay the instrument in its level pose, then confirm.
    front,   ///< Raise the front of the instrument, then confirm.
    done     ///< Nothing. The calibration is ready.
  };

  /** @brief Why the current step is not over, or why the calibration failed. */
  enum class Problem
  {
    none,
    tooFast,           ///< The accelerometer feels more than gravity.
    metal,             ///< The magnetic field changes from one place to another.
    missingDirections, ///< The instrument was not turned in every direction.
    moving,            ///< The instrument has to stay still after `confirm()`.
    notRaised          ///< The front is not high enough, or it is too high.
  };

  // --- Configuration -------------------------------------------------------

  /** @brief Shortest duration of the first step, in seconds. */
  double shortest = 30.0;
  /** @brief The first step fails after this duration, in seconds. */
  double longest = 90.0;
  /** @brief Time during which a pose has to stay still, in seconds. */
  double stillTime = 1.5;

  // --- State ---------------------------------------------------------------

  /** @brief The calibration that the guide prepares. */
  ImuCalibration calibration;
  Step step = Step::idle;
  Problem problem = Problem::none;

  /** @brief Start a calibration. The previous one stays in use meanwhile. */
  void start()
  {
    keep();
    calibration.clear();
    elapsed = 0.0;
    nextFit = shortest;
    seen = 0;
    enter(Step::turning);
  }

  /**
   * @brief Only learn the level pose and the front again, when the chip has
   * moved in the instrument.
   * @return False before the first calibration.
   */
  bool startMounting()
  {
    if(!calibration.calibrated)
    {
      return false;
    }
    keep();
    enter(Step::level);
    return true;
  }

  /** @brief Stop, and return to the previous calibration if there was one. */
  void cancel()
  {
    if(step != Step::done && hadPrevious)
    {
      calibration.restore(previous);
    }
    enter(Step::idle);
  }

  /** @brief The instrument is in the pose of the step `level` or `front`. */
  void confirm()
  {
    if(step == Step::level || step == Step::front)
    {
      holding = true;
      startHolding();
    }
  }

  /**
   * @brief Continue with one reading of the IMU.
   * @param raw Reading of the sensors, without any correction.
   * @param seconds Time since the previous reading.
   * @return True when `step` or `problem` has changed.
   */
  bool update(const Imu9Axis& raw, double seconds)
  {
    const Step previousStep = step;
    const Problem previousProblem = problem;
    if(seconds > 0.0)
    {
      period += (period > 0.0 ? 0.1 : 1.0) * (seconds - period);
    }
    if(step == Step::turning)
    {
      turn(raw, seconds);
    }
    else if(holding)
    {
      hold(raw);
    }
    return step != previousStep || problem != previousProblem;
  }

  /**
   * @brief Progress of the current step, from 0 to 1. In the first step, it
   * waits for the directions that are missing.
   */
  double progress() const
  {
    switch(step)
    {
      case Step::turning:
        return std::min({1.0, elapsed / shortest, double(directionsSeen()) / 26.0});
      case Step::level:
      case Step::front:
        return holding ? double(pose.count()) / double(pose.samples) : 0.0;
      case Step::done:
        return 1.0;
      default:
        return 0.0;
    }
  }

  /**
   * @brief True when the side `direction` of the instrument has pointed up
   * during the first step.
   * @param direction Number of a direction, x + 3 * y + 9 * z, where x, y, and z
   *        are 0, 1, or 2 for the negative side, the middle, and the positive
   *        side of an axis of the accelerometer. The number 13 is the centre and
   *        stays false.
   */
  bool hasSeen(int direction) const { return (seen >> direction) & 1u; }

  /** @brief How many of the 26 directions have pointed up. */
  int directionsSeen() const
  {
    int count = 0;
    for(int i = 0; i < 27; ++i)
    {
      count += hasSeen(i);
    }
    return count;
  }

  /** @brief What to do in the current step, in English. */
  const char* instruction() const
  {
    switch(step)
    {
      case Step::turning:
        return "Turn the instrument slowly in every direction, upside down included.";
      case Step::level:
        return "Lay the instrument level and leave it still, then confirm.";
      case Step::front:
        return "Raise the front of the instrument by about 30 degrees, then confirm.";
      case Step::done:
        return "The instrument is calibrated.";
      default:
        return "Start the calibration, away from metal furniture and speakers.";
    }
  }

  /** @brief How to solve the current problem, in English. Empty without one. */
  const char* advice() const
  {
    switch(problem)
    {
      case Problem::tooFast:
        return "The movement is too fast. Turn the instrument more slowly.";
      case Problem::metal:
        return "The magnetic field changes. Move away from metal and speakers.";
      case Problem::missingDirections:
        return "Some directions are missing. Show every side to the ceiling.";
      case Problem::moving:
        return "The instrument moves. Leave it still.";
      case Problem::notRaised:
        return "Raise only the front, by about 30 degrees.";
      default:
        return "";
    }
  }

private:
  /** Largest standard deviations at rest, in radians per second and in g. */
  static constexpr double stillRate = 0.02;
  static constexpr double stillGravity = 0.05;

  double elapsed = 0.0;
  double nextFit = 0.0;
  double period = 0.0;
  /** One bit per direction that has pointed up. */
  std::uint32_t seen = 0;

  bool hadPrevious = false;
  ImuCalibration::Values previous{};

  bool holding = false;
  NeutralPose mounting;
  /** Means of the sensors while a pose is held. */
  GyroCalibration rest;
  GyroCalibration pose;

  void keep()
  {
    hadPrevious = calibration.calibrated;
    previous = calibration.save();
  }

  void enter(Step next)
  {
    step = next;
    problem = Problem::none;
    holding = false;
  }

  void turn(const Imu9Axis& raw, double seconds)
  {
    calibration.add(raw, seconds);
    markDirection(raw.accl);
    elapsed += seconds;
    if(elapsed < nextFit)
    {
      return;
    }
    nextFit = elapsed + 1.0;
    if(calibration.fit())
    {
      enter(Step::level);
      return;
    }
    const Problem reason = diagnose();
    if(elapsed > longest)
    {
      enter(Step::idle);
    }
    problem = reason;
  }

  Problem diagnose() const
  {
    const ImuCalibration& c = calibration;
    if(c.accl.error > c.accl.maxError)
    {
      return Problem::tooFast;
    }
    if(c.magn.error > c.magn.maxError || c.error > c.maxError)
    {
      return Problem::metal;
    }
    if(c.gyro.error > c.gyro.maxError)
    {
      return Problem::tooFast;
    }
    return Problem::missingDirections;
  }

  void markDirection(const Coord3D& up)
  {
    const double length = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
    if(!(length > 0.0))
    {
      return;
    }
    // 0.38 is the sine of 22.5 degrees, half of the way between two directions.
    const auto side
        = [&](double v) { return v > 0.38 * length ? 2 : v < -0.38 * length ? 0 : 1; };
    seen |= std::uint32_t(1) << (side(up.x) + 3 * side(up.y) + 9 * side(up.z));
  }

  void startHolding()
  {
    const double samples = period > 0.0 ? stillTime / period : 0.0;
    rest = GyroCalibration(std::size_t(std::clamp(samples, 10.0, 10000.0)), 0.0);
    pose = GyroCalibration(rest.samples, stillGravity * calibration.accl.radius);
    // `rest` receives raw readings, because it finds the raw bias.
    const double unit = std::cbrt(std::abs(calibration.gyroShape.determinant()));
    // The performer can hold the instrument in the hand to raise its front.
    rest.maxStdDev = step == Step::level ? stillRate / unit : HUGE_VAL;
  }

  void hold(const Imu9Axis& raw)
  {
    const bool rests = rest.update(raw.gyro);
    const bool holds = pose.update(calibration.apply(raw).accl);
    if(rest.rejected || pose.rejected)
    {
      problem = Problem::moving;
      return; // both start again
    }
    if(!rests || !holds)
    {
      return;
    }
    if(step == Step::level)
    {
      calibration.gyroBias = rest.bias;
      mounting = {};
      mounting.setLevel(pose.bias);
      enter(Step::front);
    }
    else if(mounting.setFront(pose.bias))
    {
      calibration.mount(mounting.rotation);
      enter(Step::done);
    }
    else
    {
      holding = false;
      problem = Problem::notRaised;
    }
  }
};
}
