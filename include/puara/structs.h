/**
* @file structs.h
* @brief Basic coordinate and sensor data structures used throughout puara-gestures.
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
*/

#pragma once

#include <vector>

namespace puara_gestures
{

/**
 * @brief Basic coordinate and sensor data structures used throughout puara-gestures.
 *
 * These lightweight structs are intended for simple numeric storage and
 * fast passing by value between gesture algorithms. They provide a common
 * representation for 1D/2D/3D coordinates, IMU data, and spherical values.
 */

/**
 * @brief One-dimensional coordinate or sensor sample.
 */
struct Coord1D
{
  double x = 0.0;
};

/**
 * @brief Two-dimensional coordinate or sensor sample.
 */
struct Coord2D
{
  double x = 0.0, y = 0.0;
};

/**
 * @brief Three-dimensional coordinate or sensor sample.
 */
struct Coord3D
{
  double x = 0.0, y = 0.0, z = 0.0;
};

/**
 * @brief Roll, tilt and magnitude computed from an accelerometer only, as
 * returned by `Tilt_Roll::current_value()` (see @ref Tilt_Roll for their units).
 */
struct Simple_Orientation
{
  double roll = 0.0, tilt = 0.0, magnitude = 0.0;
};

/**
 * @brief Spherical coordinate representation.
 *
 * This struct avoids the traditional phi/theta naming ambiguity by using
 * azimuth (horizontal angle) and elevation (vertical angle).
 *
 * Aliases are provided so users can also refer to:
 *   - yaw  = azimuth
 *   - pitch = elevation
 *   - r = distance
 *
 * Copying a Spherical copies the four values. The aliases of the copy refer
 * to the copy's own fields.
 */
struct Spherical
{
  /**
   * @brief Horizontal angle in radians. The conversion functions of
   * utils.h measure it from the X axis towards the Y axis.
   */
  double azimuth = 0.0;
  /** @brief Alias of `azimuth`. */
  double& yaw = azimuth;
  /**
   * @brief Vertical angle in radians. `cartesian_to_spheric()` measures it
   * from the Z axis, and `phased_cartesian_to_spheric()` from the horizontal
   * plane.
   */
  double elevation = 0.0;
  /** @brief Alias of `elevation`. */
  double& pitch = elevation;
  /** @brief Distance from the origin. */
  double distance = 0.0;
  /** @brief Alias of `distance`. */
  double& r = distance;
  /** @brief Rotation about the pointing direction, in radians. The conversion functions leave it at 0. */
  double roll = 0.0;

  Spherical() noexcept = default;

  // The implicit copy would bind the aliases to the source object (#139).
  // Copying the values only lets the default member initializers bind
  // yaw, pitch and r to this object's fields.
  Spherical(const Spherical& other) noexcept
      : azimuth(other.azimuth)
      , elevation(other.elevation)
      , distance(other.distance)
      , roll(other.roll)
  {
  }

  Spherical& operator=(const Spherical& other) noexcept
  {
    azimuth = other.azimuth;
    elevation = other.elevation;
    distance = other.distance;
    roll = other.roll;
    return *this;
  }
};

/**
 * @brief Quaternion representation for 3D rotation or orientation.
 */
struct Quaternion
{
  double w = 1.0, x = 0.0, y = 0.0, z = 0.0;
};

/**
 * @brief Six-axis IMU sample containing accelerometer and gyroscope data.
 */
struct Imu6Axis
{
  Coord3D accl, gyro;
};

/**
 * @brief Nine-axis IMU sample containing accelerometer, gyroscope, and magnetometer data.
 */
struct Imu9Axis
{
  Coord3D accl, gyro, magn;
};

/**
 * @brief Simple container for a fixed-sized integer array.
 *
 * Used by algorithms that expect a vector-like storage with a known size.
 */
struct DiscreteArray
{
  std::vector<int> arr;
  DiscreteArray(int n) : arr(std::vector<int>(n)) {}
};

/**
 * @brief Smallest and largest value of a set of readings.
 */
template <typename T>
struct MinMax
{
  T min;
  T max;
};
}