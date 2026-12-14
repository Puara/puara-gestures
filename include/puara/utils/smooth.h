/**
* @file smooth.h
* @brief Simple rolling average smoother for recent numeric values.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2024) - https://www.edumeneses.com
*/
#pragma once

#include <boost/circular_buffer.hpp>
#include <numeric>
#include <puara/structs.h>


namespace puara_gestures::utils
{
/**
 * @class Smooth
 * @brief Simple rolling average smoother for recent numeric values.
 * @details Smooth stores the most recent values and returns their average. It is
 * intended for stabilizing noisy sensor readings in a small moving window.
 * The public field `size` defines how many values are kept. When the window
 * is full, the oldest reading is dropped as a new value arrives. The history
 * lives in a `boost::circular_buffer` allocated once, so a new reading does
 * not allocate memory.
 *
 * Example:
 * @code{.cpp}
 *   // Keep a short history of 5 values and smooth noisy readings.
 *   puara_gestures::utils::Smooth smoother(5);
 *
 *   double raw = 0.7;
 *   double filtered = smoother.smooth(raw);
 *   // filtered == 0.7 because this is the first value in the window.
 *
 *   raw = 1.3;
 *   filtered = smoother.smooth(raw);
 *   // filtered == (0.7 + 1.3) / 2 == 1.0
 *
 *   raw = 0.4;
 *   filtered = smoother.smooth(raw);
 *   // filtered == (0.7 + 1.3 + 0.4) / 3 == 0.8
 *
 *   // After five updates, the oldest samples are dropped and the average
 *   // always reflects the most recent `size` values.
 * @endcode
 *
 */
class Smooth
{
public:
  /**
   * @brief History of the most recent values, newest first.
   *
   * It is a `boost::circular_buffer` with a capacity of `size`. Reads such as
   * `empty()`, `size()`, `front()`, `back()` and iteration work as they did
   * on the earlier `std::list`.
   */
  boost::circular_buffer<double> list;

  /**
   * @brief Number of recent values to average.
   *
   * A change takes effect on the next `smooth()` or `updateList()`. A
   * smaller size keeps the newest values.
   */
  std::size_t size = 0;

  /**
   * @brief Constructor for Smooth.
   *
   * @param Size Number of previous values to include in the average.
   */
  explicit Smooth(std::size_t Size = 50)
      : list(Size)
      , size(Size)
      , sum(0.0)
  {
  }

  /**
   * @brief Smooth a new reading and return the rolling average.
   */
  double smooth(double reading)
  {
    updateList(reading);
    if (list.empty())
    {
      return 0.0;
    }
    return (sum / static_cast<double>(list.size()));
  }

  /**
   * @brief Update the rolling window with a new value.
   */
  void updateList(double reading)
  {
    // size is public, so it can differ from the capacity of list.
    if (list.capacity() != size)
    {
      list.set_capacity(size);
      sum = std::accumulate(list.begin(), list.end(), 0.0);
    }
    if (list.capacity() == 0)
    {
      return;
    }
    if (list.full())
    {
      sum -= list.back();
    }
    list.push_front(reading);
    sum += reading;
  }

  /**
   * @brief Clear the stored history and reset the sum.
   */
  void clear()
  {
    list.clear();
    sum = 0.0;
  }

private:
  double sum = 0.0;
};

}