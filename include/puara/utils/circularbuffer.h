/**
* @file circularbuffer.h
* @brief Simple circular buffer implementation.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2024) - https://www.edumeneses.com
*/

#pragma once

#include <boost/circular_buffer.hpp>
#include <puara/structs.h>

namespace puara_gestures::utils
{
/**
 * @class CircularBuffer
 * @brief Simple circular buffer wrapper for fixed-size element storage.
 *
 * @details
 * CircularBuffer stores a fixed number of values and automatically drops the
 * oldest element when new values are added beyond capacity. It is intended for
 * lightweight buffering on platforms where the Boost circular buffer is used
 * as the underlying container.
 *
 * Example:
 * @code{.cpp}
 *   // default stores doubles
 *   puara_gestures::utils::CircularBuffer<> buffer;
 *   buffer.add(1.0);
 *   buffer.add(2.0);
 *
 *   // templated for other types
 *   puara_gestures::utils::CircularBuffer<int> intBuffer(4);
 *   intBuffer.add(10);
 *   intBuffer.add(20);
 * @endcode
 *
 * @tparam T Value type stored in the buffer.
 */
template <typename T = double>
class CircularBuffer
{
public:
  /**
   * @brief Capacity of the buffer (10 by default).
   *
   * `size` is public, and code can change it at any time. The next `add()`
   * then resizes `buffer` to the new size. When the new size is smaller than
   * the number of stored values, the oldest values are dropped and the
   * newest `size` values are kept. For a capacity that never changes, use the
   * `CircularBuffer(capacity)` constructor.
   */
  std::size_t size = 10;

  /**
   * @brief Underlying storage for circular buffer elements, newest first.
   *
   * Read the values here (`buffer[0]` is the last value added). A capacity
   * set directly on `buffer` is reset to `size` by the next `add()`, so
   * change `size` to resize the buffer.
   */
  boost::circular_buffer<T> buffer = boost::circular_buffer<T>(size);

  CircularBuffer(const CircularBuffer&) = default;
  CircularBuffer(CircularBuffer&&) noexcept = default;
  CircularBuffer& operator=(const CircularBuffer&) = default;
  CircularBuffer& operator=(CircularBuffer&&) noexcept = default;

  /**
   * @brief Construct a circular buffer with the default capacity.
   */
  CircularBuffer() : buffer(size) {}

  /**
   * @brief Construct a circular buffer with a custom capacity.
   *
   * @param capacity Number of elements to retain in the buffer.
   */
  explicit CircularBuffer(std::size_t capacity) : size(capacity), buffer(capacity) {}

  /**
   * @brief Add an element at the front of the circular buffer.
   *
   * If `size` changed since the last call, the buffer is first resized to
   * `size` (see `size`). When the buffer is full, the oldest element is
   * dropped.
   *
   * @param element The value to push into the buffer.
   * @return T The same element that was added.
   */
  T add(const T& element)
  {
    // size is public, so it can differ from the capacity of buffer.
    if (buffer.capacity() != size){
      buffer.set_capacity(size);
    }
    buffer.push_front(element);
    return element;
  }
};

}
