/**
 * @file numpad.h
 * @brief Turn a stick or four direction buttons into numpad directions.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/utils/discretizer.h>

#include <boost/math/constants/constants.hpp>
#include <cmath>

namespace puara_gestures::utils
{

/**
 * @class Numpad
 * @brief Direction of a stick, a D-pad or any 2D position, written as a digit
 * of the numeric keypad.
 *
 * @details
 * The directions follow the keys of a numeric keypad, 5 being the neutral
 * position:
 *
 * @code{.unparsed}
 * 7 8 9      up-left    up       up-right
 * 4 5 6      left       neutral  right
 * 1 2 3      down-left  down     down-right
 * @endcode
 *
 * Fighting games describe their motion inputs with these digits, and
 * `puara_gestures::Combo` reads them. A tilt sensor or a touch position works
 * as well as a stick.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::Numpad stick;
 *
 * // in your loop:
 * stick.update(readStickX(), readStickY());
 * if(stick.changed)
 *   on_direction(stick.value); // 1 to 9
 * @endcode
 */
class Numpad
{
public:
  /** @brief Distance from the centre at which the stick leaves neutral (5). */
  double deadzone = 0.5;

  /**
   * @brief Share of `deadzone` that the stick has to go back to return to
   * neutral, from 0 to 1.
   *
   * With the default values the stick leaves neutral at 0.5 and returns to it
   * below 0.4, so the output does not flicker when the stick rests at the edge
   * of the dead zone.
   */
  double hysteresisRatio = 0.2;

  /**
   * @brief Margin added to both edges of the current direction, in degrees.
   *
   * Each direction covers 45 degrees. The stick has to go past the edge by
   * this margin to change direction, so the output does not flicker when the
   * stick rests between two directions.
   */
  double hysteresisDeg = 10.0;

  /**
   * @brief True (the default) when a negative Y means up, as in SDL and most
   * gamepad APIs. The four-button `update()` ignores it.
   */
  bool invertY = true;

  /** @brief Swap left and right (4 and 6, 1 and 3, 7 and 9). */
  bool mirror = false;

  /** @brief Current direction, from 1 to 9 (5 is neutral). */
  int value = 5;

  /**
   * @brief True when the last update produced a new direction. The first
   * update always does.
   */
  bool changed = false;

  /**
   * @brief Read a stick or any 2D position centred on 0.
   * @param x Horizontal position, positive to the right.
   * @param y Vertical position (see `invertY`).
   * @return The current direction, from 1 to 9.
   */
  int update(double x, double y)
  {
    const double right = mirror ? -x : x;
    const double up = invertY ? -y : y;
    const double radius = std::hypot(right, up);

    const double edge = value == 5 ? deadzone : deadzone * (1.0 - hysteresisRatio);

    // Written so that NaN gives the neutral direction.
    if(!(radius >= edge && radius > 0.0))
      return store(5);

    // Counter-clockwise from the right, in degrees.
    const double angle
        = std::atan2(up, right) * boost::math::constants::radian<double>();
    if(value != 5)
    {
      const double fromCentre
          = std::abs(std::remainder(angle - 45.0 * sectorOf(value), 360.0));
      if(fromCentre <= 22.5 + hysteresisDeg)
        return store(value);
    }
    const int sector = (static_cast<int>(std::lround(angle / 45.0)) + 8) % 8;
    return store(directions[sector]);
  }

  /**
   * @brief Read a D-pad or four buttons. Opposite buttons cancel each other.
   * @param up True while up is pressed.
   * @param down True while down is pressed.
   * @param left True while left is pressed.
   * @param right True while right is pressed.
   * @return The current direction, from 1 to 9.
   */
  int update(bool up, bool down, bool left, bool right)
  {
    const int horizontal = (static_cast<int>(right) - static_cast<int>(left))
                           * (mirror ? -1 : 1);
    const int vertical = static_cast<int>(up) - static_cast<int>(down);
    return store(5 + horizontal + 3 * vertical);
  }

  /** @brief Return to neutral, keeping the configuration. */
  void reset()
  {
    value = 5;
    changed = false;
    detector = Discretizer<int>();
  }

private:
  /** Directions counter-clockwise from the right, one per 45 degrees. */
  static constexpr int directions[8] = {6, 9, 8, 7, 4, 1, 2, 3};

  static int sectorOf(int direction)
  {
    int sector = 0;
    while(sector < 7 && directions[sector] != direction)
      sector++;
    return sector;
  }

  int store(int direction)
  {
    changed = detector.isNew(direction);
    value = direction;
    return value;
  }

  Discretizer<int> detector;
};
}
