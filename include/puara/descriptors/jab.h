/**
 * @file jab.h
 * @brief Identify directional motion from accelerometer data.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
 * @author Edu Meneses (2024) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils.h>

#include <algorithm>
#include <cmath>

namespace puara_gestures
{

/**
 * @class Jab
 * @brief 1D jab detector: one trigger per jab, with its direction and strength.
 *
 * @details
 * Jab watches one acceleration axis over a short window of samples. A jab
 * starts when the range of the window (its maximum minus its minimum) rises
 * above `threshold`. On that update `trigger` is true for one update only,
 * `direction` tells whether the swing that crossed the threshold went up
 * (+1) or down (-1), and `count` goes up by one. While the jab lasts,
 * `current_value()` returns the range signed by the direction, and
 * `intensity` holds the largest range reached. Once the jab has left the
 * window and the range is back under `threshold`, `current_value()` returns
 * 0 and the detector re-arms (after `minInterval` milliseconds when it is
 * set).
 *
 * The direction needs no rest value: the range only grows when a new
 * extreme enters the window, so the sample that crosses the threshold is
 * either the new maximum (a swing up) or the new minimum (a swing down).
 * Gravity on an axis therefore does not need to be removed first.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::Jab jab;
 * jab.threshold = 2.5; // in the unit of the data, g here
 *
 * // in your sensor loop:
 * jab.update(sensor.readY());
 * if(jab.trigger)
 *   on_jab(jab.direction);
 * @endcode
 *
 * The range still grows after `trigger`, so read `intensity` a few
 * milliseconds later when the strength matters (docs/examples.md shows how).
 *
 * The window is counted in updates (10 by default, see `window()`): call
 * `update()` once per new sensor sample, so the window lasts the same time
 * whatever the rate of the loop that calls it.
 *
 * @note Up to version 0.2.0 (1.0.0 of the Arduino library), `threshold` was an
 * `int`, `current_value()` kept the last range above the threshold until the
 * next jab, and its sign only told whether both extremes were negative. The
 * notes of version 1.1.0 in CHANGELOG.md explain how to stay on that behaviour.
 *
 * You can also tie an external variable and call `update()` without
 * arguments. `Jab2D` and `Jab3D` follow the same pattern for 2D and 3D axes.
 *
 * Jab reads an acceleration. For a signal that describes a position, such as
 * the elevation of an arm that drops, use `Sweep`. `docs/sweep.md` compares
 * the two.
 *
 * @ingroup puara_gestures_descriptors
 */
class Jab
{
public:
  /**
   * @brief Range (maximum minus minimum over the window) above which a jab
   * starts, in the unit of the data.
   */
  double threshold = 5.0;

  /**
   * @brief Minimum time between two jabs, in milliseconds.
   *
   * 0 (the default) re-arms the detector as soon as the range is back under
   * `threshold`.
   */
  unsigned long minInterval = 0;

  /** @brief True only on the update where a jab starts. */
  bool trigger = false;

  /** @brief +1 if the last jab started with a swing up, -1 with a swing down, 0 before the first jab. */
  int direction = 0;

  /** @brief Largest range reached during the last jab, held until the next one. */
  double intensity = 0.0;

  /** @brief Number of jabs detected since construction or `reset()`. */
  unsigned int count = 0;

  Jab() noexcept
      : tied_data(nullptr)
  {
  }

  Jab(const Jab&) noexcept = default;
  Jab(Jab&&) noexcept = default;
  Jab& operator=(const Jab&) noexcept = default;
  Jab& operator=(Jab&&) noexcept = default;

  explicit Jab(double* tied)
      : tied_data(tied)
  {
  }

  explicit Jab(Coord1D* tied)
      : tied_data(&(tied->x))
  {
  }

  /**
   * @brief Process one sample, timed with the library clock.
   * @param data New value on the monitored axis.
   * @return The signed range while a jab lasts, 0 otherwise.
   */
  double update(double data)
  {
    return Jab::update(
        data, static_cast<long>(puara_gestures::utils::getCurrentTimeMilliseconds()));
  }

  /**
   * @brief Process one sample at a time given by the caller.
   *
   * Use this overload for recorded data, a host clock, or tests.
   *
   * @param data New value on the monitored axis.
   * @param timeMs Time of the sample, in milliseconds.
   * @return The signed range while a jab lasts, 0 otherwise.
   */
  double update(double data, long timeMs)
  {
    trigger = false;
    const auto range_now = minmax.update(data);
    const double range = range_now.max - range_now.min;

    if(state == Ready)
    {
      if(range > threshold)
      {
        trigger = true;
        count++;
        if(data >= range_now.max)
          direction = 1;
        else if(data <= range_now.min)
          direction = -1;
        else
          direction = data >= previous ? 1 : -1;
        intensity = range;
        lastJabTime = timeMs;
        state = Jabbing;
      }
    }
    else if(range <= threshold)
    {
      // The window has to be quiet before the next jab. A jab that came during
      // minInterval can still be in the window when the interval ends, and it
      // would otherwise fire late, on a rest sample, with the wrong direction.
      const bool intervalElapsed
          = static_cast<unsigned long>(timeMs - lastJabTime) >= minInterval;
      state = intervalElapsed ? Ready : Waiting;
    }
    else if(state == Jabbing)
    {
      intensity = std::max(intensity, range);
    }

    previous = data;
    value = state == Jabbing ? direction * range : 0.0;
    return value;
  }

  /**
   * @brief Update the detector from a `Coord1D` sample.
   * @param reading The sampled coordinate containing the X axis value.
   * @return 1 when the update is processed.
   */
  int update(Coord1D reading)
  {
    Jab::update(reading.x);
    return 1;
  }

  /**
   * @brief Update the detector using the tied external input value.
   *
   * @return 1 if the tied value exists and the update was processed
   *         0 otherwise.
   */
  int update()
  {
    if(tied_data != nullptr)
    {
      Jab::update(*tied_data);
      return 1;
    }
    else
    {
      // should we assert here, it seems like an error to call update() without a tied_value?
      return 0;
    }
  }

  /**
   * @brief Get the current jab value.
   * @return The range signed by `direction` while a jab lasts, 0 otherwise.
   */
  double current_value() const { return value; }

  /**
   * @brief Set the length of the window, in updates (10 by default).
   *
   * A longer window catches slower jabs and re-arms later. Setting it clears
   * the samples already in the window.
   *
   * @param samples Number of updates in the window (at least 2).
   * @return The window length that was set.
   */
  std::size_t window(std::size_t samples)
  {
    windowSize = samples < 2 ? 2 : samples;
    minmax = puara_gestures::utils::RollingMinMax<double>(windowSize);
    return windowSize;
  }

  /** @brief Length of the window, in updates. */
  std::size_t window() const { return windowSize; }

  /** @brief Clear the window, the outputs and the count, and re-arm. */
  void reset()
  {
    minmax = puara_gestures::utils::RollingMinMax<double>(windowSize);
    trigger = false;
    direction = 0;
    intensity = 0.0;
    count = 0;
    value = 0.0;
    previous = 0.0;
    state = Ready;
    lastJabTime = 0;
  }

  /**
   * @brief Connect the detector to an external `Coord1D` source.
   * @param new_tie Pointer to the external coordinate struct.
   * @return 1 when the tie succeeds.
   */
  int tie(Coord1D* new_tie)
  {
    tied_data = &(new_tie->x);
    return 1;
  }

private:
  enum State
  {
    Ready,   ///< The next range above `threshold` starts a jab.
    Jabbing, ///< The range is still above `threshold`.
    Waiting  ///< The jab ended, and `minInterval` has not.
  };

  const double* tied_data{};
  double value = 0.0;
  double previous = 0.0;
  State state = Ready;
  long lastJabTime = 0;
  std::size_t windowSize = 10;

  /** Minimum and maximum over the last `windowSize` updates. */
  puara_gestures::utils::RollingMinMax<double> minmax{windowSize};
};

/**
 * @class Jab2D
 * @brief 2D directional impulse detector.
 *
 * @details
 * Jab2D runs one Jab detector on X and one on Y (see Jab for how a jab is
 * detected). Each axis has its own `trigger`, `direction` and `intensity`,
 * and `strongest()` names the axis that jabbed hardest on this update.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::Jab2D jab2d;
 * jab2d.threshold(2.0);
 *
 * // in your loop:
 * jab2d.update(sensor.readX(), sensor.readY());
 * if(jab2d.triggered())
 *   on_jab(jab2d.strongest()); // 0 for X, 1 for Y
 * @endcode
 */
class Jab2D
{
public:
  /** @brief Jab detectors of the X and Y axes, with their own settings and outputs. */
  Jab x{}, y{};

  Jab2D() = default;
  Jab2D(const Jab2D&) noexcept = default;
  Jab2D(Jab2D&&) noexcept = default;
  Jab2D& operator=(const Jab2D&) noexcept = default;
  Jab2D& operator=(Jab2D&&) noexcept = default;

  explicit Jab2D(Coord2D* tied) noexcept
      : x(&(tied->x))
      , y(&(tied->y))
  {
  }

  /**
   * @brief Update both X and Y jab detectors using direct input values.
   * @param readingX X-axis acceleration reading.
   * @param readingY Y-axis acceleration reading.
   * @return 1 when the update is processed.
   */
  int update(double readingX, double readingY)
  {
    x.update(readingX);
    y.update(readingY);
    return 1;
  }

  /**
   * @brief Update both X and Y jab detectors from a coordinate sample.
   * @param reading The sampled 2D coordinate.
   * @return 1 when the update is processed.
   */
  int update(Coord2D reading)
  {
    x.update(reading.x);
    y.update(reading.y);
    return 1;
  }

  /**
   * @brief Update both X and Y detectors using tied external input values.
   * @return 1 when the update is processed.
   */
  int update()
  {
    x.update();
    y.update();
    return 1;
  }

  /**
   * @brief Update both axes at a time given by the caller.
   * @param reading The sampled 2D coordinate.
   * @param timeMs Time of the sample, in milliseconds.
   * @return 1 when the update is processed.
   */
  int update(Coord2D reading, long timeMs)
  {
    x.update(reading.x, timeMs);
    y.update(reading.y, timeMs);
    return 1;
  }

  /**
   * @brief Set the length of the window of every axis, in updates.
   * @param samples Number of updates in the window (at least 2).
   * @return The window length that was set.
   */
  std::size_t window(std::size_t samples)
  {
    x.window(samples);
    y.window(samples);
    return x.window();
  }

  /**
   * @brief Set the minimum time between two jabs on the same axis, in milliseconds.
   * @param ms Minimum interval (0 re-arms as soon as the range falls back).
   * @return The interval that was set.
   */
  unsigned long minInterval(unsigned long ms)
  {
    x.minInterval = ms;
    y.minInterval = ms;
    return ms;
  }

  /** @brief True when at least one axis started a jab on the last update. */
  bool triggered() const { return x.trigger || y.trigger; }

  /**
   * @brief Axis that started the strongest jab on the last update.
   * @return 0 for X, 1 for Y, -1 when no axis started a jab.
   */
  int strongest() const
  {
    int axis = -1;
    double best = 0.0;
    const Jab* axes[] = {&x, &y};
    for(int i = 0; i < 2; i++)
    {
      if(axes[i]->trigger && axes[i]->intensity > best)
      {
        best = axes[i]->intensity;
        axis = i;
      }
    }
    return axis;
  }

  /** @brief Reset every axis (see Jab::reset()). */
  void reset()
  {
    x.reset();
    y.reset();
  }

  /**
   * @brief Get the current per-axis jab values.
   * @return For each axis, its range signed by its direction while it jabs, 0 otherwise.
   */
  Coord2D current_value() const
  {
    Coord2D answer;
    answer.x = x.current_value();
    answer.y = y.current_value();
    return answer;
  }

  /**
   * @brief Get the resultant magnitude of the X and Y jab values.
   *
   * Combines the two per-axis values into one, sqrt(x^2 + y^2), for a jab in
   * any direction of the plane (a diagonal jab scores higher than either of
   * its axes alone). It is 0 once no axis is jabbing.
   * @return The length of the 2D jab vector.
   */
  double magnitude() const
  {
    const double jx = x.current_value();
    const double jy = y.current_value();
    return std::sqrt(jx * jx + jy * jy);
  }

  /**
   * @brief Set a common threshold for both X and Y detectors.
   * @param new_threshold Threshold value to apply.
   * @return The threshold value that was set.
   */
  double threshold(double new_threshold)
  {
    x.threshold = new_threshold;
    y.threshold = new_threshold;
    return new_threshold;
  }
};

/**
 * @class Jab3D
 * @brief 3D directional impulse detector.
 *
 * @details
 * Jab3D runs one Jab detector on each of X, Y and Z (see Jab for how a jab
 * is detected). Each axis has its own `trigger`, `direction` and
 * `intensity`. A real jab often moves more than one axis, so
 * `strongest()` names the axis that jabbed hardest on this update.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::Jab3D jab3d;
 * jab3d.threshold(2.0); // g
 *
 * // in your loop, once per new sample:
 * jab3d.update(sensor.readX(), sensor.readY(), sensor.readZ());
 * switch(jab3d.strongest())
 * {
 *   case 1: on_jab_y(jab3d.y.direction, jab3d.y.intensity); break;
 *   case 2: on_jab_z(jab3d.z.direction, jab3d.z.intensity); break;
 *   default: break;
 * }
 * @endcode
 */
class Jab3D
{
public:
  /** @brief Jab detectors of the X, Y and Z axes, with their own settings and outputs. */
  Jab x{}, y{}, z{};

  Jab3D() = default;
  Jab3D(const Jab3D&) noexcept = default;
  Jab3D(Jab3D&&) noexcept = default;
  Jab3D& operator=(const Jab3D&) noexcept = default;
  Jab3D& operator=(Jab3D&&) noexcept = default;

  explicit Jab3D(Coord3D* tied)
      : x(&(tied->x))
      , y(&(tied->y))
      , z(&(tied->z))
  {
  }

  /**
   * @brief Update the detectors using direct X/Y/Z input values.
   * @param readingX X-axis acceleration reading.
   * @param readingY Y-axis acceleration reading.
   * @param readingZ Z-axis acceleration reading.
   * @return 1 when the update is processed.
   */
  int update(double readingX, double readingY, double readingZ)
  {
    x.update(readingX);
    y.update(readingY);
    z.update(readingZ);
    return 1;
  }

  /**
   * @brief Update the detectors from a 3D coordinate sample.
   * @param reading The sampled 3D coordinate.
   * @return 1 when the update is processed.
   */
  int update(Coord3D reading)
  {
    x.update(reading.x);
    y.update(reading.y);
    z.update(reading.z);
    return 1;
  }

  /**
   * @brief Update the detectors using tied external input values.
   * @return 1 when the update is processed.
   */
  int update()
  {
    x.update();
    y.update();
    z.update();
    return 1;
  }

  /**
   * @brief Update the three axes at a time given by the caller.
   * @param reading The sampled 3D coordinate.
   * @param timeMs Time of the sample, in milliseconds.
   * @return 1 when the update is processed.
   */
  int update(Coord3D reading, long timeMs)
  {
    x.update(reading.x, timeMs);
    y.update(reading.y, timeMs);
    z.update(reading.z, timeMs);
    return 1;
  }

  /**
   * @brief Set the length of the window of every axis, in updates.
   * @param samples Number of updates in the window (at least 2).
   * @return The window length that was set.
   */
  std::size_t window(std::size_t samples)
  {
    x.window(samples);
    y.window(samples);
    z.window(samples);
    return x.window();
  }

  /**
   * @brief Set the minimum time between two jabs on the same axis, in milliseconds.
   * @param ms Minimum interval (0 re-arms as soon as the range falls back).
   * @return The interval that was set.
   */
  unsigned long minInterval(unsigned long ms)
  {
    x.minInterval = ms;
    y.minInterval = ms;
    z.minInterval = ms;
    return ms;
  }

  /** @brief True when at least one axis started a jab on the last update. */
  bool triggered() const { return x.trigger || y.trigger || z.trigger; }

  /**
   * @brief Axis that started the strongest jab on the last update.
   * @return 0 for X, 1 for Y, 2 for Z, -1 when no axis started a jab.
   */
  int strongest() const
  {
    int axis = -1;
    double best = 0.0;
    const Jab* axes[] = {&x, &y, &z};
    for(int i = 0; i < 3; i++)
    {
      if(axes[i]->trigger && axes[i]->intensity > best)
      {
        best = axes[i]->intensity;
        axis = i;
      }
    }
    return axis;
  }

  /** @brief Reset every axis (see Jab::reset()). */
  void reset()
  {
    x.reset();
    y.reset();
    z.reset();
  }

  /**
   * @brief Get the current per-axis jab values.
   * @return For each axis, its range signed by its direction while it jabs, 0 otherwise.
   */
  Coord3D current_value() const
  {
    Coord3D answer;
    answer.x = x.current_value();
    answer.y = y.current_value();
    answer.z = z.current_value();
    return answer;
  }

  /**
   * @brief Get the resultant magnitude of the X, Y and Z jab values.
   *
   * Combines the three per-axis values into one, sqrt(x^2 + y^2 + z^2), for
   * a jab in any direction. It is 0 once no axis is jabbing.
   * @return The length of the 3D jab vector.
   */
  double magnitude() const
  {
    const double jx = x.current_value();
    const double jy = y.current_value();
    const double jz = z.current_value();
    return std::sqrt(jx * jx + jy * jy + jz * jz);
  }

  /**
   * @brief Set a common threshold for X, Y, and Z jab detectors.
   * @param new_threshold Threshold value to apply.
   * @return The threshold value that was set.
   */
  double threshold(double new_threshold)
  {
    x.threshold = new_threshold;
    y.threshold = new_threshold;
    z.threshold = new_threshold;
    return new_threshold;
  };
};
}