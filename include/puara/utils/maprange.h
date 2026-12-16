/**
 * @file maprange.h
 * @brief Utilities for remapping values between numeric ranges.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
 * @author Edu Meneses (2024) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>

namespace puara_gestures::utils
{

/**
 * @class MapRangeImpl
 * @brief Remaps values from one numeric range to another, in the type `T`.
 *
 * @details
 * MapRangeImpl stores its ranges and computes in `T`, for code that works in
 * a type other than `double` (an `int` ADC reading mapped to an `int` PWM
 * duty, or `float` throughout to save memory on a microcontroller).
 * `MapRange` is `MapRangeImpl<double>` with extra overloads for `float` and
 * `int` inputs, and existing code keeps using it.
 *
 * Example:
 * @code{.cpp}
 *   puara_gestures::utils::MapRangeImpl<int> toPwm;
 *   toPwm.inMin = 0;
 *   toPwm.inMax = 1023; // 10-bit ADC
 *   toPwm.outMin = 0;
 *   toPwm.outMax = 255; // 8-bit PWM
 *
 *   int duty = toPwm.range(512); // 127 (127.6 truncated, see the note)
 * @endcode
 *
 * The edge cases follow `MapRange`. If `inMax == inMin` or
 * `outMin == outMax`, every input maps to `outMin`. Reversed ranges invert
 * the mapping.
 *
 * @note Integer types. The mapping computes
 * `(in - inMin) * (outMax - outMin) / (inMax - inMin) + outMin` in `T`
 * (in `int` for types smaller than `int`), which has three consequences:
 *   - The division truncates, so the result is rounded toward `outMin`
 *     (512 on 0 to 1023 gives 127 on 0 to 255, and 128 on 255 to 0).
 *     `MapRange::range(int)` computes in `double` and truncates the result
 *     toward 0, so it can differ from `MapRangeImpl<int>` by 1.
 *   - The product `(in - inMin) * (outMax - outMin)` must fit in `T`.
 *     1023 by 255 (260865) fits in a 32-bit `int` (ESP32). On a board with
 *     a 16-bit `int` (AVR), it overflows, and `MapRangeImpl<long>` is needed.
 *   - With an unsigned type, a negative difference wraps around. Keep both
 *     ranges increasing (`inMin < inMax` and `outMin < outMax`) and the input
 *     at or above `inMin`.
 *
 * @tparam T Arithmetic type of the input, the ranges and the output.
 */
template <typename T>
class MapRangeImpl
{
public:
  /**
   * @brief Last input value that was remapped.
   */
  T current_in{};

  /**
   * @brief Minimum value of the input range.
   */
  T inMin{};

  /**
   * @brief Maximum value of the input range.
   */
  T inMax{};

  /**
   * @brief Minimum value of the output range.
   */
  T outMin{};

  /**
   * @brief Maximum value of the output range.
   */
  T outMax{};

  /**
   * @brief Remap an input from the configured input range to the output range.
   *
   * @param in Input value to remap.
   * @return Mapped value in the configured output range (see the note on
   * integer types).
   */
  T range(T in)
  {
    current_in = in;
    if (inMax == inMin) {
        return outMin;               // avoid divide by zero
    }
    if (outMin == outMax) {
        return outMin;               // constant output range
    }
    // Types smaller than int are computed in int, then converted back to T.
    return static_cast<T>((in - inMin) * (outMax - outMin) / (inMax - inMin) + outMin);
  }
};

/**
 * @class MapRange
 * @brief Simple class to remap values from one numeric range to another.
 *
 * @details
 * This helper is useful for scaling sensor values, normalizing feature inputs,
 * or converting between coordinate ranges.
 *
 *  Example usage:
 * @code
 *   puara_gestures::utils::MapRange mapper;
 *   mapper.inMin = 0;
 *   mapper.inMax = 1023;
 *   mapper.outMin = 0;
 *   mapper.outMax = 1;
 *
 *   double normalized = mapper.range(512); // ~0.5
 *   double normalized2 = mapper.range(1023); // 1.0
 *   double normalized3 = mapper.range(0); // 0.0
 * @endcode
 *
 * @note
 *   - `inMin` / `inMax` defines the source range for the input value.
 *   - `outMin` / `outMax` defines the target range for the mapped output.
 *   - If `outMin == outMax`, every input maps to the constant value `outMin`.
 *   - If `inMax == inMin`, the implementation returns `outMin` to avoid a divide-by-zero.
 *   - Reversed ranges are supported:
 *     - `inMin > inMax` inverts the direction of the input mapping.
 *     - `outMin > outMax` inverts the direction of the output mapping.
 *
 * MapRange is `MapRangeImpl<double>` with overloads for float and int values.
 * The int overload computes in double and truncates the result toward 0. To
 * store the ranges and compute in another type, use `MapRangeImpl<T>`.
 */
class MapRange : public MapRangeImpl<double>
{
public:
  using MapRangeImpl<double>::range;

  /**
   * @brief Remap a float input from the configured input range to the output range.
   *
   * @param in Float input value to remap.
   * @return Mapped value in the configured output range.
   */
  float range(float in)
  {
    double casted_in = static_cast<double>(in);
    return static_cast<float>(range(casted_in));
  }

  /**
   * @brief Remap an integer input from the configured input range to the output range.
   *
   * The mapping is computed in double, and the result is truncated toward 0.
   *
   * @param in Integer input value to remap.
   * @return Mapped value in the configured output range.
   */
  int range(int in)
  {
    double casted_in = static_cast<double>(in);
    return static_cast<int>(range(casted_in));
  }
};

}
