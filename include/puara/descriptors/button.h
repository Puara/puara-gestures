/**
* @file button.h
* @brief Helper to identify taps, double taps, triple taps, counts and holds from discrete button inputs.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2024) - https://www.edumeneses.com
*/


#pragma once

#include <puara/utils.h>

namespace puara_gestures
{
  /**
   * @class Button
   * @brief Simple helper for discrete button inputs to identify taps, double
   * taps, triple taps, counts and holds.
   *
   * Example usage with tied data:
   * @code
   * #include <puara/descriptors/button.h>
   *
   * int button_data = 0;
   * puara_gestures::Button button(&button_data); // Tied to external button_data variable
   *
   * void setup() {
   *   pinMode(BUTTON_PIN, INPUT_PULLUP);
   * }
   *
   * void loop() {
   *   button_data = digitalRead(BUTTON_PIN);
   *   button.update(); // Reads from tied button_data automatically
   *
   *   Serial.print("tap: %u ", button.tap);
   *   Serial.print("doubleTap: %u ", button.doubleTap);
   *   Serial.print("tripleTap: %u ", button.tripleTap);
   *   Serial.print("hold: %u ", button.hold);
   *   Serial.print("pressTime: %u ", button.pressTime);
   *   Serial.print("count: %u\n", button.count);
   * }
   * @endcode
   *
   * The optional `tied_data` pointer lets the button instance read its
   * input value from an external integer each time `update()` is called.
   * In this example, `button_data` is updated before `button.update()` and
   * the button object uses the latest value automatically.
   *
   * If you prefer not to use `tied_data`, call `button.update(value)`
   * directly with the input value.
   *
   * @ingroup puara_gestures_descriptors
   */
class Button
{
private:
  long timer = 0;
  const int* tied_data{};

public:
  /**
   * @brief Default-construct a Button without tied input data.
   *
   * Use `update(value)` to provide input directly.
   */
  Button() noexcept
  : tied_data(nullptr)
  {
  }

  Button(const Button&) noexcept = default;
  Button(Button&&) noexcept = default;
  Button& operator=(const Button&) noexcept = default;
  Button& operator=(Button&&) noexcept = default;

  /**
   * @brief Construct a Button tied to external input data.
   *
   * When tied, calling `update()` reads the current value from `tied_data`.
   * @param tied Pointer to an external integer source for button input.
   */
  explicit Button(int* tied)
  : tied_data(tied)
  {
  }

  /**
   * @brief Releases counted in the current tap window.
   *
   * Each release that ends a short press adds one and restarts the window.
   * When no press follows within `countInterval` milliseconds, `tap`,
   * `doubleTap` or `tripleTap` reports the count and `count` returns to 0.
   * The release that ends a hold is not counted.
   */
  unsigned int count = 0;
  /**
   * @brief True while the input is at or above `threshold`.
   */
  bool press = false;
  /**
   * @brief 1 during the one update in which a window closes with exactly one
   * release, otherwise 0.
   */
  unsigned int tap = 0;
  /**
   * @brief 1 during the one update in which a window closes with two
   * releases, otherwise 0.
   */
  unsigned int doubleTap = 0;
  /**
   * @brief 1 during the one update in which a window closes with three
   * releases, otherwise 0. Four or more releases set none of the three flags.
   */
  unsigned int tripleTap = 0;
  /**
   * @brief True once a press has lasted longer than `holdInterval`
   * milliseconds, until its release.
   */
  bool hold = false;
  /**
   * @brief Duration of the last press that ended before becoming a hold, in
   * milliseconds.
   */
  unsigned int pressTime = 0;
  /**
   * @brief Input level at or above which the button counts as pressed.
   */
  double threshold = 1;
  /**
   * @brief Milliseconds without a new press, after the last release, before
   * the taps of a window are reported (default 200).
   */
  unsigned int countInterval = 200;
  /**
   * @brief Milliseconds a press must last to become a hold (default 5000).
   */
  unsigned int holdInterval = 5000;

  /**
   * @brief Update the button from a direct input value.
   *
   * This method updates internal tap/hold state using the provided value.
   * @param value Current button input value.
   */
  void update(double value)
  {
    long currentTime = static_cast<long>(puara_gestures::utils::getCurrentTimeMilliseconds());
    if(value >= threshold)
    {
      if(!press)
      {
        press = true;
        timer = currentTime;
      }
      if(currentTime - timer > holdInterval)
      {
        hold = true;
      }
    }
    else if(hold)
    {
      // The release of a hold does not count as a tap.
      hold = false;
      press = false;
      count = 0;
    }
    else
    {
      if(press)
      {
        press = false;
        pressTime = currentTime - timer;
        timer = currentTime;
        count++;
      }
    }
    if(!press && (currentTime - timer > countInterval))
    {
      switch(count)
      {
        case 0:
          tap = 0;
          doubleTap = 0;
          tripleTap = 0;
          break;
        case 1:
          tap = 1;
          doubleTap = 0;
          tripleTap = 0;
          break;
        case 2:
          tap = 0;
          doubleTap = 1;
          tripleTap = 0;
          break;
        case 3:
          tap = 0;
          doubleTap = 0;
          tripleTap = 1;
          break;
      }
      count = 0;
    }
  }

  /**
   * @brief Update the button from the tied external input value.
   *
   * This overload reads the latest input from `tied_data` and processes it.
   * @return 1 when update succeeds; 0 if no tied input is available.
   */
  int update()
  {
    if(tied_data != nullptr)
    {
      Button::update(*tied_data);
      return 1;
    }
    else
    {
      // should we assert here, it seems like an error to call update() without a tied_value?
      return 0;
    }
  }
};
}
