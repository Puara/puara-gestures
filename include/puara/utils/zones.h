/**
 * @file zones.h
 * @brief Divide the range of a signal into zones.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <algorithm>
#include <cmath>

namespace puara_gestures::utils
{

/**
 * @class Zones
 * @brief Tells in which part of its range a signal is, without flickering
 * between two parts.
 *
 * @details
 * The range from `min` to `max` is divided into `count` zones of the same width,
 * numbered from 0. A slider can choose one of four presets, and a pressure
 * sensor can give a soft, a medium and a strong touch. @ref SchmittTrigger does
 * the same with two states.
 *
 * The signal has to go past the edge of its zone by a margin
 * (`hysteresisRatio`) to change zone, so noise at an edge has no effect. A value
 * below `min` is in the first zone, and a value above `max` in the last one.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::Zones presets(0.0, 1.0, 4);
 *
 * // in your loop:
 * presets.update(readSlider());
 * if(presets.changed)
 *   selectPreset(presets.value); // 0 to 3
 * @endcode
 *
 * @ingroup puara_gestures_utils
 */
class Zones
{
public:
  /** @brief Value of the signal at the start of the first zone. */
  double min = 0.0;
  /**
   * @brief Value of the signal at the end of the last zone. It can be smaller
   * than `min`, which reverses the order of the zones.
   */
  double max = 1.0;
  /** @brief Number of zones. A value below 1 counts as 1. */
  int count = 4;
  /**
   * @brief Margin past the edge of a zone, as a share of its width.
   *
   * With the default value and zones of 0.25, the signal goes from zone 0 to
   * zone 1 at 0.30 and back at 0.20. Keep it below 0.5.
   */
  double hysteresisRatio = 0.2;

  /** @brief Current zone, from 0 to `count - 1` (-1 before the first update). */
  int value = -1;
  /**
   * @brief True when the last update produced a new zone. The first update
   * always does.
   */
  bool changed = false;

  Zones() = default;

  /**
   * @brief Construct with a range and a number of zones.
   * @param minValue See `min`.
   * @param maxValue See `max`.
   * @param zoneCount See `count`.
   */
  Zones(double minValue, double maxValue, int zoneCount)
      : min(minValue)
      , max(maxValue)
      , count(zoneCount)
  {
  }

  /**
   * @brief Read a new value of the signal. NaN leaves the zone as it is.
   * @return The current zone, from 0 to `count - 1`.
   */
  int update(double signal)
  {
    changed = false;
    const int last = std::max(count, 1) - 1;
    // 1.5 is the middle of zone 1.
    const double position = (signal - min) / (max - min) * (last + 1);
    if(std::isnan(position))
    {
      return value;
    }

    const bool started = value >= 0 && value <= last;
    if(started && position >= value - hysteresisRatio
       && position < value + 1 + hysteresisRatio)
    {
      return value;
    }
    const int zone
        = static_cast<int>(std::clamp(std::floor(position), 0.0, double(last)));
    changed = zone != value;
    value = zone;
    return value;
  }

  /** @brief Forget the current zone, keeping the configuration. */
  void reset()
  {
    value = -1;
    changed = false;
  }
};
}
