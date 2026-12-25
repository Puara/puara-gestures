/**
 * @file sweep.h
 * @brief Detect a large change of a continuous signal within a given time.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils.h>

#include <cmath>

#include <algorithm>
#include <array>
#include <cstddef>

namespace puara_gestures
{

/**
 * @class Sweep
 * @brief One trigger each time a continuous signal moves by more than
 * `threshold` within `windowMs` milliseconds.
 *
 * @details
 * Feed Sweep a signal that describes a position: the elevation of an arm in
 * degrees, a slider, a distance, the height of a hand. A sweep starts when
 * the signal is more than `threshold` above its lowest value of the last
 * `windowMs` milliseconds (a sweep up), or more than `threshold` below its
 * highest value (a sweep down). On that update `trigger` is true for one
 * update only, `direction` is +1 or -1, and `count` goes up by one. While the
 * sweep lasts, `current_value()` returns the size of the change signed by the
 * direction, and `intensity` holds the largest change reached. The sweep ends
 * once the change in its direction is back to half of `threshold` or less,
 * either because the signal came back or because the movement has left the
 * window. `current_value()` then returns 0 and that direction re-arms.
 *
 * `windowMs` and `threshold` together set the slowest movement that counts: a
 * signal that needs more than `windowMs` to cross `threshold` is ignored.
 *
 * Typical uses: an arm that drops, a hand that rises to the ceiling, a fader
 * thrown to one end, a performer who walks quickly away from a sensor.
 *
 * Example (an arm that drops by more than 54 degrees in 600 ms):
 * @code{.cpp}
 * puara_gestures::Sweep drop;
 * drop.threshold = 54.0; // in the unit of the data, degrees here
 * drop.windowMs = 600;
 * drop.smoothMs = 120;
 * drop.minInterval = 1500;
 * drop.watch = puara_gestures::Sweep::Down;
 *
 * // in your sensor loop:
 * drop.update(readElevation());
 * if(drop.trigger)
 *   on_drop();
 * @endcode
 *
 * Sweep and Jab both compare extremes over a window, and they answer
 * different questions. Jab reads an acceleration, counts its window in
 * samples, and reports a burst on the first swing in either direction. Sweep
 * reads a position, measures its window in milliseconds, and keeps the two
 * directions apart, so it detects an arm that drops right after it was
 * raised. `docs/sweep.md` compares them in detail.
 *
 * The window follows the time of the samples, and a reading holds until the
 * next one. `update()` can therefore run once per reading, or in a faster
 * loop that passes the last reading again. A source that sends a value only
 * when it changes (a fader over OSC) works as well: the value it rested on
 * still counts when the next one arrives.
 *
 * @note Unwrap an angle that can cross the limit of its range (an azimuth
 * from 180 to -180 degrees) with `utils::Unwrap` first. The jump between the
 * two ends of the range counts as a sweep.
 *
 * @note The window keeps the extremes of at most 33 slices of `windowMs / 32`
 * milliseconds, so the memory it takes does not depend on the sensor rate and
 * `update()` does not allocate. Readings closer together than one slice share
 * it, which makes the window up to one slice longer.
 *
 * @ingroup puara_gestures_descriptors
 */
class Sweep
{
public:
  /** @brief Direction of a sweep, and the choice of the ones to report. */
  enum Direction
  {
    Down = -1,
    Both = 0,
    Up = 1
  };

  /** @brief Change above which a sweep starts, in the unit of the data. */
  double threshold = 1.0;

  /** @brief Time the change may take, in milliseconds. */
  unsigned long windowMs = 500;

  /**
   * @brief Time constant of the low-pass filter applied to the data, in
   * milliseconds (0, the default, turns it off).
   *
   * The filter keeps sensor noise from adding to the change. It also delays
   * the trigger, and it lowers the change that a very short movement reaches.
   */
  unsigned long smoothMs = 0;

  /**
   * @brief Minimum time between two sweeps, in milliseconds, whatever their
   * direction. A sweep that starts during that time is ignored.
   */
  unsigned long minInterval = 0;

  /** @brief Directions that trigger. */
  Direction watch = Both;

  /** @brief True only on the update where a sweep starts. */
  bool trigger = false;

  /** @brief +1 if the last sweep went up, -1 if it went down, 0 before the first one. */
  int direction = 0;

  /**
   * @brief Largest change reached during the last sweep, held until the next
   * one. It grows after `trigger`, until the movement ends.
   */
  double intensity = 0.0;

  /** @brief Number of sweeps detected since construction or `reset()`. */
  unsigned int count = 0;

  /** @brief The data after the low-pass filter (equal to the data when `smoothMs` is 0). */
  double smoothed = 0.0;

  Sweep() noexcept
      : tied_data(nullptr)
  {
  }

  Sweep(const Sweep&) noexcept = default;
  Sweep(Sweep&&) noexcept = default;
  Sweep& operator=(const Sweep&) noexcept = default;
  Sweep& operator=(Sweep&&) noexcept = default;

  explicit Sweep(double* tied)
      : tied_data(tied)
  {
  }

  explicit Sweep(Coord1D* tied)
      : tied_data(&(tied->x))
  {
  }

  /**
   * @brief Process one sample, timed with the library clock.
   * @param data New value of the signal.
   * @return The signed change while a sweep lasts, 0 otherwise.
   */
  double update(double data)
  {
    return Sweep::update(
        data, static_cast<long>(puara_gestures::utils::getCurrentTimeMilliseconds()));
  }

  /**
   * @brief Process one sample at a time given by the caller.
   *
   * Use this overload for recorded data, a host clock, or tests. When the
   * time goes back (a host transport that loops), the window, the filter and
   * `minInterval` start again from this sample.
   *
   * @param data New value of the signal.
   * @param timeMs Time of the sample, in milliseconds.
   * @return The signed change while a sweep lasts, 0 otherwise.
   */
  double update(double data, long timeMs)
  {
    trigger = false;
    follow(data, timeMs);

    const MinMax<double> range = updateWindow(smoothed, timeMs);
    const double rise = smoothed - range.min;
    const double fall = range.max - smoothed;

    if(intervalRunning
       && static_cast<unsigned long>(timeMs - lastSweepTime) >= minInterval)
      intervalRunning = false;

    // Both calls are needed on every update, because each one also arms or
    // disarms its direction. A crossing during minInterval disarms, so it
    // cannot fire late when the interval ends.
    const bool up = crossAndDisarm(rise, armedUp);
    const bool down = crossAndDisarm(fall, armedDown);

    if(!intervalRunning && ((up && watch != Down) || (down && watch != Up)))
    {
      trigger = true;
      count++;
      direction = (up && watch != Down) ? 1 : -1;
      intensity = 0.0;
      lastSweepTime = timeMs;
      intervalRunning = true;
      active = true;
    }
    else if(active && (direction > 0 ? armedUp : armedDown))
    {
      active = false;
    }

    const double change = direction > 0 ? rise : fall;
    if(active)
      intensity = std::max(intensity, change);
    value = active ? direction * change : 0.0;
    return value;
  }

  /**
   * @brief Update the detector from a `Coord1D` sample.
   * @param reading The sampled coordinate containing the X axis value.
   * @return The signed change while a sweep lasts, 0 otherwise.
   */
  double update(Coord1D reading) { return Sweep::update(reading.x); }

  /**
   * @brief Update the detector using the tied external input value.
   * @return 1 if the tied value exists and the update was processed
   *         0 otherwise.
   */
  int update()
  {
    if(tied_data == nullptr)
      return 0;
    Sweep::update(*tied_data);
    return 1;
  }

  /**
   * @brief Get the current sweep value.
   * @return The change signed by `direction` while a sweep lasts, 0 otherwise.
   */
  double current_value() const { return value; }

  /** @brief Clear the window, the filter, the outputs and the count, keeping the configuration. */
  void reset()
  {
    trigger = false;
    direction = 0;
    intensity = 0.0;
    count = 0;
    smoothed = 0.0;
    value = 0.0;
    started = false;
    active = false;
    armedUp = true;
    armedDown = true;
    intervalRunning = false;
    lastTime = 0;
    lastSweepTime = 0;
    sliceStart = 0;
    sliceCount = 0;
  }

  /**
   * @brief Connect the detector to an external double source.
   * @param new_tie Pointer to the external value.
   * @return 1 when the tie succeeds.
   */
  int tie(double* new_tie)
  {
    tied_data = new_tie;
    return 1;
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
  /** Extremes of the readings received during one slice of the window. */
  struct Slice
  {
    long start;
    double min;
    double max;
  };

  static constexpr std::size_t slicesPerWindow = 32;

  /** Updates `smoothed`, and starts again when the time goes back. */
  void follow(double data, long timeMs)
  {
    if(!started || timeMs < lastTime)
    {
      started = true;
      intervalRunning = false;
      sliceCount = 0;
      smoothed = data;
    }
    else if(smoothMs == 0)
    {
      smoothed = data;
    }
    else
    {
      const double elapsed = static_cast<double>(timeMs - lastTime);
      smoothed += (data - smoothed)
                  * (1.0 - std::exp(-elapsed / static_cast<double>(smoothMs)));
    }
    lastTime = timeMs;
  }

  /**
   * True on the update where `change` goes above the threshold, which disarms
   * the direction. A change of half the threshold or less arms it again.
   */
  bool crossAndDisarm(double change, bool& armed) const
  {
    if(change > threshold)
    {
      const bool wasArmed = armed;
      armed = false;
      return wasArmed;
    }
    if(change <= 0.5 * threshold)
      armed = true;
    return false;
  }

  Slice& slice(std::size_t i) { return slices[(sliceStart + i) % slices.size()]; }

  void dropOldestSlice()
  {
    sliceStart = (sliceStart + 1) % slices.size();
    sliceCount--;
  }

  MinMax<double> updateWindow(double data, long timeMs)
  {
    // A reading holds until the next one, so the oldest slice stays until the
    // one after it covers the start of the window.
    while(sliceCount > 1
          && static_cast<unsigned long>(timeMs - slice(1).start) >= windowMs)
      dropOldestSlice();

    const unsigned long sliceMs = (windowMs + slicesPerWindow - 1) / slicesPerWindow;
    if(sliceCount > 0
       && static_cast<unsigned long>(timeMs - slice(sliceCount - 1).start) < sliceMs)
    {
      Slice& newest = slice(sliceCount - 1);
      newest.min = std::min(newest.min, data);
      newest.max = std::max(newest.max, data);
    }
    else
    {
      if(sliceCount == slices.size())
        dropOldestSlice();
      sliceCount++;
      slice(sliceCount - 1) = {timeMs, data, data};
    }

    MinMax<double> range{data, data};
    for(std::size_t i = 0; i < sliceCount; i++)
    {
      range.min = std::min(range.min, slice(i).min);
      range.max = std::max(range.max, slice(i).max);
    }
    return range;
  }

  const double* tied_data{};
  double value = 0.0;
  bool started = false;
  bool active = false;
  bool armedUp = true;
  bool armedDown = true;
  bool intervalRunning = false;
  long lastTime = 0;
  long lastSweepTime = 0;

  std::array<Slice, slicesPerWindow + 1> slices{};
  std::size_t sliceStart = 0;
  std::size_t sliceCount = 0;
};
}
