/**
 * @file ellipsoidCalibration.h
 * @brief Calibration of a magnetometer or an accelerometer that fits an
 * ellipsoid to the readings.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/includeEigen.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace puara_gestures::utils
{

/**
 * @class EllipsoidCalibration
 * @brief Finds the errors of a magnetometer or of an accelerometer by fitting
 * an ellipsoid to its readings, and corrects them.
 *
 * @details When a magnetometer turns in every direction, its perfect readings
 * lie on a sphere centred on zero. Two effects change that sphere. Magnets and
 * currents in the instrument move its centre (hard iron), and steel parts
 * squash it into an ellipsoid whose axes can point anywhere (soft iron). This
 * class looks for the ellipsoid that is the closest to the readings, and
 * `apply()` turns it back into a sphere. An accelerometer that turns slowly
 * reads gravity, so its offset and its scale errors do the same to its
 * readings.
 *
 * To calibrate a device that has both sensors, use @ref ImuCalibration. It also
 * finds the turn between their axes, which this class cannot see. Its
 * calibrated readings keep the axes of the sensor as well as possible.
 *
 * @ref Embedded_Magnetometer_Calibration works from the smallest and largest
 * value of each axis. It is lighter, and it is only right when the axes of the
 * ellipsoid are those of the sensor. It also depends on six readings, so one
 * bad reading is enough to move the result.
 *
 * Turn the device slowly in every direction, upside down included, while
 * `add()` receives its readings. Stay away from metal furniture and speakers.
 * Then call `fit()`, which refuses a calibration that would be bad and says why:
 * @li `error` is large when the readings do not lie on an ellipsoid (metal
 *     nearby, bad readings, or an accelerometer that moves too fast).
 * @li `uncertainty` is large when the readings miss some directions.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::EllipsoidCalibration calibration;
 *
 * // while the performer turns the instrument in every direction:
 * calibration.add(readMag());
 *
 * // then, once:
 * if (!calibration.fit()) {
 *   Serial.println("Try again, in more directions and away from metal.");
 * }
 *
 * // on every reading:
 * imu.magn = calibration.apply(readMag());
 * @endcode
 *
 * The class does not store the readings, so its size stays the same (about
 * 1 kB) however long the calibration lasts. To restore a calibration after a
 * restart, save the members `bias` and `shape`.
 *
 * The fit minimizes the algebraic distance under a fixed trace, which gives a
 * linear problem that does not depend on the position or the rotation of the
 * ellipsoid.
 *
 * @ingroup puara_gestures_utils
 */
class EllipsoidCalibration
{
public:
  // --- Configuration -------------------------------------------------------

  /** @brief Length of the calibrated readings. */
  double radius = 1.0;
  /** @brief Fewest different readings that `fit()` accepts. */
  std::size_t minSamples = 100;
  /** @brief Largest `error` that `fit()` accepts. */
  double maxError = 0.05;
  /** @brief Largest `uncertainty` that `fit()` accepts. */
  double maxUncertainty = 0.01;

  // --- Results -------------------------------------------------------------

  /** @brief Centre of the readings (hard iron or offset), which `apply()` removes. */
  Coord3D bias{};
  /** @brief Correction of the shape (soft iron), applied after `bias` is removed. */
  Eigen::Matrix3d shape = Eigen::Matrix3d::Identity();
  /** @brief True once `fit()` has accepted a calibration. */
  bool calibrated = false;
  /**
   * @brief How far the readings of the last `fit()` are from the ellipsoid, as
   * a share of its radius (root mean square). 0.02 is a good value.
   */
  double error = 0.0;
  /**
   * @brief Expected error of the last `fit()` in its worst direction, as a share
   * of the radius. It grows when readings are missing around that direction,
   * and it is 1 when there are too few of them to find an ellipsoid. At 0.01,
   * the calibrated direction can be 1 to 3 degrees off.
   */
  double uncertainty = 0.0;

  // --- Calibration ---------------------------------------------------------

  /**
   * @brief Add one reading to the next `fit()`, in any unit.
   *
   * A reading equal to the previous one is ignored, because it comes from a
   * loop that is faster than the sensor.
   * @return False when the reading is ignored.
   */
  bool add(const Coord3D& reading)
  {
    const Eigen::Vector3d r{reading.x, reading.y, reading.z};
    if(samples == 0)
    {
      origin = r;
    }
    else if(r == previous)
    {
      return false;
    }
    previous = r;
    const Terms t = terms(r - origin);
    sums += t * t.transpose();
    ++samples;
    return true;
  }

  /** @brief Number of readings that the next `fit()` will use. */
  std::size_t count() const { return samples; }

  /** @brief Forget the readings and start again. The calibration stays. */
  void clear()
  {
    samples = 0;
    sums.setZero();
  }

  /**
   * @brief Compute the calibration from the readings added since `clear()`.
   *
   * It can be called several times while the readings come in, to stop as soon
   * as they are enough.
   * @return True when the calibration is good. Otherwise the previous one stays,
   *         and `error` and `uncertainty` tell what is wrong.
   */
  bool fit()
  {
    error = 0.0;
    uncertainty = 1.0;
    if(samples < std::max<std::size_t>(minSamples, 10))
    {
      return false;
    }

    // Least squares: the squared length of a reading (the last term) from its
    // nine other terms. The scale makes the terms comparable in any unit.
    const Vector9d squareSums = sums.diagonal().head<9>();
    if(!(squareSums.minCoeff() > 0.0))
    {
      return false; // the readings lie in a plane
    }
    const Vector9d scale = squareSums.cwiseSqrt().cwiseInverse();
    const Solver solver(
        scale.asDiagonal() * sums.topLeftCorner<9, 9>() * scale.asDiagonal());
    if(!(solver.vectorD().minCoeff() > 1e-12))
    {
      return false; // the same, in a plane at an angle
    }
    const Vector9d u = scale.asDiagonal()
                       * solver.solve(scale.asDiagonal() * sums.col(9).head<9>());

    // The surface is now (p - centre)' * form * (p - centre) = size.
    Eigen::Matrix3d form;
    form << 1.0 - u[0] - u[1], -u[2], -u[3],      //
        -u[2], 1.0 - u[0] + 2.0 * u[1], -u[4],     //
        -u[3], -u[4], 1.0 + 2.0 * u[0] - u[1];
    const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> axes(form);
    if(!(axes.eigenvalues().minCoeff() > 0.0))
    {
      return false; // it is open, like a tube or a saddle
    }
    const Eigen::Matrix3d fromSphere = axes.operatorInverseSqrt();
    const Eigen::Vector3d centre = fromSphere * fromSphere * u.segment<3>(5);
    const double size = u[8] + centre.dot(form * centre);
    if(!(size > 0.0))
    {
      return false;
    }

    // These errors are those of a squared length. The length has half of them.
    Terms residual;
    residual << -u, 1.0;
    const double squares = std::max(0.0, residual.dot(sums * residual));
    error = 0.5 * std::sqrt(squares / double(samples)) / size;
    const double noise = squares / double(samples - 9);
    const double worst
        = largestVariance(solver, scale, centre, std::sqrt(size) * fromSphere);
    uncertainty = std::min(1.0, 0.5 * std::sqrt(noise * worst) / size);
    if(error > maxError || uncertainty > maxUncertainty)
    {
      return false;
    }

    const Eigen::Vector3d newBias = origin + centre;
    bias = {newBias.x(), newBias.y(), newBias.z()};
    shape = radius / std::sqrt(size) * axes.operatorSqrt();
    calibrated = true;
    return true;
  }

  /** @brief A calibrated reading. */
  Coord3D apply(const Coord3D& reading) const
  {
    const Eigen::Vector3d r
        = shape
          * Eigen::Vector3d{reading.x - bias.x, reading.y - bias.y, reading.z - bias.z};
    return {r.x(), r.y(), r.z()};
  }

private:
  using Vector9d = Eigen::Matrix<double, 9, 1>;
  using Terms = Eigen::Matrix<double, 10, 1>;
  using Solver = Eigen::LDLT<Eigen::Matrix<double, 9, 9>>;

  /** Sums of the products of the terms of every reading. */
  Eigen::Matrix<double, 10, 10> sums = Eigen::Matrix<double, 10, 10>::Zero();
  /** First reading. The terms count from it, which keeps them small. */
  Eigen::Vector3d origin = Eigen::Vector3d::Zero();
  Eigen::Vector3d previous = Eigen::Vector3d::Zero();
  std::size_t samples = 0;

  /**
   * The terms of the equation of an ellipsoid at the point `p`. The sum of its
   * three squared terms is fixed, which excludes the solution where all are 0.
   */
  static Terms terms(const Eigen::Vector3d& p)
  {
    const double x = p.x(), y = p.y(), z = p.z();
    Terms t;
    t << x * x + y * y - 2.0 * z * z, x * x - 2.0 * y * y + z * z, 2.0 * x * y,
        2.0 * x * z, 2.0 * y * z, 2.0 * x, 2.0 * y, 2.0 * z, 1.0, p.squaredNorm();
    return t;
  }

  /**
   * How much the noise of the readings moves the ellipsoid, for a noise of 1, in
   * the worst of 26 directions (the faces, edges and corners of a cube).
   */
  static double largestVariance(
      const Solver& solver, const Vector9d& scale, const Eigen::Vector3d& centre,
      const Eigen::Matrix3d& fromSphere)
  {
    double largest = 0.0;
    for(int i = 0; i < 27; ++i)
    {
      const Eigen::Vector3d direction(i % 3 - 1, i / 3 % 3 - 1, i / 9 - 1);
      if(direction.isZero())
      {
        continue;
      }
      const Terms t = terms(centre + fromSphere * direction.normalized());
      const Vector9d scaled = scale.asDiagonal() * t.head<9>();
      largest = std::max(largest, scaled.dot(solver.solve(scaled)));
    }
    return largest;
  }
};
}
