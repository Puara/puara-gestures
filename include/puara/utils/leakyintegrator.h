/**
* @file leakyintegrator.h
* @brief Input smoothing with leak and timing control.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2024) - https://www.edumeneses.com
*/
#pragma once

#include <puara/utils/chrono.h>
  
namespace puara_gestures::utils
{
/**
 * @class LeakyIntegrator
 * @brief Input smoothing with leak and timing control.
 *
 * This class combines the current reading with a fraction of the previous
 * output, so the signal changes more smoothly over time.
 *
 * Example:
 * @code
 *   puara_gestures::utils::LeakyIntegrator integrator(0.0, 0.0, 0.5, 0, 0);
 *   double out1 = integrator.integrate(10.0); // out1 == 10.0
 *   double out2 = integrator.integrate(17.0); // out2 == 22.0, because 17 + 10*0.5
 *   double out3 = integrator.integrate(5.0);  // out3 == 16.0, because 5 + 22*0.5
 * @endcode
 *
 *  In this example the integrator keeps half of the previous output on each step.
 *  A `leak` of 0.0 ignores history, and 1.0 fully retains it.
 */
class LeakyIntegrator
{
public:
  /**
   * @brief The most recent filtered output.
   */
  double current_value{};

  /**
   * @brief Previous integrator output used by the leak formula.
   */
  double old_value{};

  /**
   * @brief Leak factor between 0 and 1.
   */
  double leak{};

  /**
   * @brief Target update frequency in Hz. Use 0 or negative to disable timing.
   */
  int frequency{};

  /**
   * @brief Last update timestamp in milliseconds.
   */
  unsigned long long timer{};

  /**
   * @brief Construct an integrator with its initial state and settings.
   * @param currentValue Initial output.
   * @param oldValue Initial history combined with the first reading.
   * @param leakValue Leak factor between 0 and 1 (see `leak`).
   * @param freq Leak rate in Hz (see `frequency`). Use 0 to leak on every call.
   * @param timerValue Time of the last leak step, in milliseconds.
   */
  explicit LeakyIntegrator(
      double currentValue = 0, double oldValue = 0, double leakValue = 0.5,
      int freq = 100, unsigned long long timerValue = 0)
      : current_value(currentValue)
      , old_value(oldValue)
      , leak(leakValue)
      , frequency(freq)
      , timer(timerValue)
  {
  }

  /**
   * @brief Integrate a new sample with explicit history, leak, rate and timer.
   *
   * This behaves like an attenuator: each new reading is combined with a
   * fraction of the previous value, controlled by `leakValue`. With
   * `freq > 0` the leak is applied at most once per period (1000 / `freq`
   * milliseconds). Between leak steps the reading is added to `oldValue`
   * without attenuation. The shorter overloads forward the members
   * (`old_value`, `leak`, `frequency`, `timer`) to this one.
   *
   * @param reading New value to add into the integrator.
   * @param oldValue Previous output to combine with the reading.
   * @param leakValue Leak factor between 0 and 1.
   * @param freq Leak rate in Hz. Use 0 or negative to leak on every call.
   * @param timerValue Time of the last leak step, in milliseconds. It is
   *        set to the current time whenever a leak step happens.
   * @return The updated integrator output.
   */
  double integrate(
      double reading, double oldValue, double leakValue, int freq,
      unsigned long long& timerValue)
  {
    if(freq <= 0)
    {
      current_value = reading + (oldValue * leakValue);
    }
    else
    {
      const unsigned long long now = utils::getCurrentTimeMilliseconds();
      const unsigned long long period = 1000ULL / static_cast<unsigned long long>(freq);
      if(now < timerValue || now - timerValue < period)
      {
        // Less than one period since the last leak step.
        current_value = reading + oldValue;
      }
      else
      {
        current_value = reading + (oldValue * leakValue);
        timerValue = now;
      }
    }
    old_value = current_value;
    return current_value;
  }

  /**
   * @brief Integrate with a caller-owned timer.
   *
   * Uses the member `old_value` and `frequency`. The leak period is tracked
   * in `timerValue`, which this call updates on each leak step.
   *
   * @param reading New value to add into the integrator.
   * @param leakValue Leak factor between 0 and 1.
   * @param timerValue Time of the last leak step, in milliseconds.
   * @return The updated integrator output.
   */
  double integrate(double reading, double leakValue, unsigned long long& timerValue)
  {
    return this->integrate(reading, old_value, leakValue, frequency, timerValue);
  }

  /**
   * @brief Integrate with a given leak factor, using the member settings and timer.
   * @param reading New value to add into the integrator.
   * @param leakValue Leak factor between 0 and 1 for this call.
   * @return The updated integrator output.
   */
  double integrate(double reading, double leakValue)
  {
    return this->integrate(reading, old_value, leakValue, frequency, timer);
  }

  /**
   * @brief Integrate with the member settings (`leak`, `frequency`, `timer`).
   * @param reading New value to add into the integrator.
   * @return The updated integrator output.
   */
  double integrate(double reading)
  {
    return this->integrate(reading, old_value, leak, frequency, timer);
  }
};

}

