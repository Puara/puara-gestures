/**
* @file gyroCalibration.h
* @brief Gyroscope bias calibration from samples taken at rest.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
* @author Edu Meneses (2026) - https://www.edumeneses.com
*/
#pragma once

#include <cmath>
#include <cstddef>
#include <puara/structs.h>

namespace puara_gestures::utils
{
/**
 * @class GyroCalibration
 * @brief Estimates the gyroscope bias (its output at rest) and removes it.
 *
 * @details A MEMS gyroscope reports a small non-zero rate when it does not
 * move. Orientation filters integrate the rate, so this bias turns into a
 * drift that grows with time. GyroCalibration averages `samples` readings
 * taken while the device is still and stores the mean of each axis in
 * `bias`. `apply()` then subtracts it from every new reading.
 *
 * The device must stay still during an attempt. GyroCalibration measures the
 * standard deviation of each axis over the attempt and rejects the attempt
 * when one of them is above `maxStdDev` (the device moved). A rejected
 * attempt keeps the previous `bias`, and the next `update()` starts a new
 * attempt.
 *
 * Mean and variance are computed with Welford's online algorithm (Welford,
 * 1962, also in Knuth, The Art of Computer Programming, vol. 2), which
 * stores three running values per axis and stays accurate over long runs.
 *
 * Bias changes with temperature and time, so a device that runs for a long
 * time can call `update()` again whenever it is still (for instance while a
 * @ref puara_gestures::Stillness descriptor reports `still`). Each accepted attempt replaces
 * `bias`.
 *
 * All values are in the units of the readings. The default `maxStdDev` of
 * 1.0 suits degrees per second. For radians per second, use about 0.02.
 *
 * Example:
 * @code{.cpp}
 *   puara_gestures::utils::GyroCalibration gyroCal(200, 1.0);
 *
 *   // At startup, with the device on a table:
 *   while (!gyroCal.calibrated) {
 *     gyroCal.update(readGyro());   // readGyro() returns a Coord3D in deg/s
 *   }
 *
 *   // Afterwards, on every reading:
 *   puara_gestures::Coord3D gyro = gyroCal.apply(readGyro());
 * @endcode
 *
 * @ingroup puara_gestures_utils
 */
class GyroCalibration
{
public:
  /**
   * @brief Number of readings averaged in one attempt.
   *
   * A change takes effect on the next attempt. A value of 0 is treated as 1.
   */
  std::size_t samples = 200;

  /**
   * @brief Largest standard deviation, on any axis, that an attempt accepts.
   */
  double maxStdDev = 1.0;

  /**
   * @brief Bias of each axis from the last accepted attempt, zero before.
   */
  Coord3D bias{};

  /**
   * @brief Standard deviation of each axis over the last finished attempt.
   */
  Coord3D stdDev{};

  /**
   * @brief True once an attempt has been accepted.
   */
  bool calibrated = false;

  /**
   * @brief True only on the update() that ends an attempt with a rejection.
   */
  bool rejected = false;

  GyroCalibration() noexcept = default;

  /**
   * @param sampleCount Number of readings averaged in one attempt.
   * @param maxStdDevValue Largest standard deviation an attempt accepts.
   */
  GyroCalibration(std::size_t sampleCount, double maxStdDevValue) noexcept
      : samples(sampleCount)
      , maxStdDev(maxStdDevValue)
  {
  }

  /**
   * @brief Add a reading taken while the device is still.
   *
   * @param gyro Raw gyroscope reading.
   * @return True on the reading that completes an accepted attempt, which
   * updates `bias`. False otherwise, including the reading that ends a
   * rejected attempt (`rejected` is then true).
   */
  bool update(const Coord3D& gyro) noexcept
  {
    rejected = false;
    ++n;
    const double count = static_cast<double>(n);
    accumulate(gyro.x, meanX, m2X, count);
    accumulate(gyro.y, meanY, m2Y, count);
    accumulate(gyro.z, meanZ, m2Z, count);

    if(n < (samples > 0 ? samples : 1))
      return false;

    stdDev = {std::sqrt(m2X / count), std::sqrt(m2Y / count), std::sqrt(m2Z / count)};
    const bool still
        = stdDev.x <= maxStdDev && stdDev.y <= maxStdDev && stdDev.z <= maxStdDev;
    if(still)
    {
      bias = {meanX, meanY, meanZ};
      calibrated = true;
    }
    else
    {
      rejected = true;
    }
    restart();
    return still;
  }

  /**
   * @brief Remove the bias from a reading.
   *
   * Before the first accepted attempt, `bias` is zero and the reading comes
   * back unchanged.
   */
  Coord3D apply(const Coord3D& gyro) const noexcept
  {
    return {gyro.x - bias.x, gyro.y - bias.y, gyro.z - bias.z};
  }

  /**
   * @brief Number of readings in the attempt in progress.
   */
  std::size_t count() const noexcept { return n; }

  /**
   * @brief Discard the attempt in progress and keep `bias`.
   *
   * Call it when the device moves in the middle of an attempt, so the next
   * update() starts a fresh one.
   */
  void restart() noexcept
  {
    n = 0;
    meanX = meanY = meanZ = 0.0;
    m2X = m2Y = m2Z = 0.0;
  }

  /**
   * @brief Forget the bias and the attempt in progress.
   */
  void reset() noexcept
  {
    restart();
    bias = {};
    stdDev = {};
    calibrated = false;
    rejected = false;
  }

private:
  std::size_t n = 0;
  double meanX = 0.0, meanY = 0.0, meanZ = 0.0;
  double m2X = 0.0, m2Y = 0.0, m2Z = 0.0;

  static void accumulate(double value, double& mean, double& m2, double count) noexcept
  {
    const double delta = value - mean;
    mean += delta / count;
    m2 += delta * (value - mean);
  }
};
}
