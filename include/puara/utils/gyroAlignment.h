/**
 * @file gyroAlignment.h
 * @brief Finds the axes, the unit, and the offset of a gyroscope from the
 * movement that another sensor sees.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/ellipsoidCalibration.h>
#include <puara/utils/includeEigen.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace puara_gestures::utils
{

/**
 * @class GyroAlignment
 * @brief Finds the axes, the unit, and the offset of a gyroscope by comparing
 * it with a magnetometer or an accelerometer.
 *
 * @details When a device turns, the magnetic field and gravity stay where they
 * are, so the sensor that measures them sees them turn the other way. The
 * gyroscope measures the same turn. This class looks for the matrix and the
 * offset that make both agree. The matrix can hold any order and any sign of
 * the axes, a mount at an angle, and any unit, so `apply()` returns radians per
 * second in the axes of the other sensor.
 *
 * To calibrate a complete IMU, use @ref ImuCalibration, which contains this
 * class. The magnetometer is the better reference. The accelerometer also feels
 * the movement of the hand, which adds an error of about 3 % to the scale when
 * the sensor is 15 cm from the wrist.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::EllipsoidCalibration magn;
 * puara_gestures::utils::GyroAlignment gyro;
 *
 * // while the performer turns the instrument slowly in every direction:
 * magn.add(readMag());
 * gyro.add(readMag(), readGyro(), secondsSinceLastReading);
 *
 * // then, once:
 * bool good = magn.fit() && gyro.fit(magn);
 *
 * // on every reading:
 * imu.gyro = gyro.apply(readGyro());
 * @endcode
 *
 * The class does not store the readings (its size is about 3 kB).
 *
 * @ingroup puara_gestures_utils
 */
class GyroAlignment
{
public:
  // --- Configuration -------------------------------------------------------

  /** @brief Largest `error` that `fit()` accepts. */
  double maxError = 0.25;
  /** @brief Largest `uncertainty` that `fit()` accepts. */
  double maxUncertainty = 0.05;

  // --- Results -------------------------------------------------------------

  /** @brief Reading of the gyroscope at rest, which `apply()` removes. */
  Coord3D bias{};
  /**
   * @brief Matrix from a reading without its `bias` to radians per second in the
   * axes of the other sensor. Its determinant is negative when the axes of the
   * gyroscope are left-handed.
   */
  Eigen::Matrix3d shape = Eigen::Matrix3d::Identity();
  /** @brief True once `fit()` has accepted a calibration. */
  bool calibrated = false;
  /**
   * @brief Share of the movement that the gyroscope does not explain, beyond the
   * noise of the other sensor. It is below 0.15 for good readings. It is large
   * when the gyroscope reaches the limit of its range, or when `seconds` is
   * wrong. With an accelerometer, the movement of the hand counts as noise, and
   * the value says little.
   */
  double error = 0.0;
  /**
   * @brief Largest expected error of `shape`, as a share of its size. 0.01 is
   * 1 % of the rate, or an axis turned by half a degree. It is 1 when the
   * readings miss a turn about one of the axes. It is also 1 when this turn never
   * changes speed, because it then looks like an offset. With a magnetometer, the
   * real error was about 4 times smaller in our simulations.
   */
  double uncertainty = 0.0;

  // --- Calibration ---------------------------------------------------------

  /**
   * @brief Add one reading to the next `fit()`.
   * @param direction Reading of the magnetometer or of the accelerometer, in any
   *        unit. It can change less often than the one of the gyroscope.
   * @param gyro Reading of the gyroscope, in any unit.
   * @param seconds Time since the previous reading. After a pause of more than
   *        0.25 seconds, the class starts again from this reading, because it
   *        does not know how the device turned meanwhile.
   */
  void add(const Coord3D& direction, const Coord3D& gyro, double seconds)
  {
    const Eigen::Vector3d d{direction.x, direction.y, direction.z};
    const Eigen::Vector3d g{gyro.x, gyro.y, gyro.z};
    const bool follows = started && seconds > 0.0 && seconds <= longestPause;
    if(!started)
    {
      origin = d;
      started = true;
    }
    if(!follows)
    {
      startStep(d);
    }
    else
    {
      turned += 0.5 * seconds * (previousGyro + g);
      elapsed += seconds;
      // A sensor that is slower than the loop repeats its reading.
      if(elapsed >= shortestStep && d != previousDirection)
      {
        endStep(d);
        startStep(d);
      }
    }
    previousDirection = d;
    previousGyro = g;
  }

  /** @brief Number of steps that the next `fit()` will use, 20 per second at most. */
  std::size_t count() const { return steps; }

  /** @brief Forget the readings and start again. The calibration stays. */
  void clear()
  {
    sums.setZero();
    steps = 0;
    started = false;
  }

  /**
   * @brief Compute the calibration from the readings added since `clear()`.
   * @param reference Calibration of the other sensor, after a successful
   *        `fit()`.
   * @return True when the calibration is good. Otherwise the previous one stays.
   */
  bool fit(const EllipsoidCalibration& reference)
  {
    error = 0.0;
    uncertainty = 1.0;
    if(steps < fewestSteps)
    {
      return false;
    }

    // Turns a raw direction, counted from `origin` and followed by 1, into a
    // calibrated one of length 1.
    const Coord3D& b = reference.bias;
    Eigen::Matrix<double, 3, 4> toUnit;
    toUnit << reference.shape,
        reference.shape * (origin - Eigen::Vector3d{b.x, b.y, b.z});
    toUnit /= reference.radius;

    Matrix12d squares;
    Vector12d target;
    for(int i = 0; i < 4; ++i)
    {
      for(int j = 0; j < 4; ++j)
      {
        const Eigen::Matrix3d s
            = toUnit * sums.block<4, 4>(4 * i, 4 * j) * toUnit.transpose();
        squares.block<3, 3>(3 * i, 3 * j)
            = s.trace() * Eigen::Matrix3d::Identity() - s;
      }
      const Eigen::Matrix3d s = toUnit * sums.block<4, 3>(4 * i, 16)
                                * toUnit.leftCols<3>().transpose();
      target.segment<3>(3 * i)
          << s(2, 1) - s(1, 2), s(0, 2) - s(2, 0), s(1, 0) - s(0, 1);
    }
    if(!(squares.diagonal().minCoeff() > 0.0))
    {
      return false; // the device or the gyroscope did not move
    }
    // The scale makes the unknowns comparable in any unit.
    const Vector12d scale = squares.diagonal().cwiseSqrt().cwiseInverse();
    squares = scale.asDiagonal() * squares * scale.asDiagonal();
    const Eigen::LDLT<Eigen::Ref<Matrix12d>> solver(squares);
    if(!(solver.vectorD().minCoeff() > 1e-9))
    {
      return false; // the device did not turn about every axis
    }
    const Vector12d best
        = scale.asDiagonal() * solver.solve(scale.asDiagonal() * target);
    const Eigen::Map<const Eigen::Matrix3d> matrix(best.data());
    if(!(std::abs(matrix.determinant()) > 0.0))
    {
      return false;
    }

    const double moved = (toUnit.leftCols<3>() * sums.block<3, 3>(16, 16)
                          * toUnit.leftCols<3>().transpose())
                             .trace();
    const double residual = std::max(0.0, moved - best.dot(target));
    // Each step holds the noise of two readings, on three axes.
    const double noise = 6.0 * double(steps) * reference.error * reference.error;
    error = moved > noise
                ? std::sqrt(std::max(0.0, residual - noise) / (moved - noise))
                : 1.0;
    double worst = 0.0;
    for(int i = 0; i < 9; ++i)
    {
      const Vector12d one = scale[i] * Vector12d::Unit(i);
      const double variance = one.dot(solver.solve(one));
      worst = std::max(worst, variance / matrix.col(i / 3).squaredNorm());
    }
    uncertainty = std::min(1.0, std::sqrt(residual / double(3 * steps - 12) * worst));
    if(error > maxError || uncertainty > maxUncertainty)
    {
      return false;
    }

    shape = matrix;
    const Eigen::Vector3d rest = -matrix.inverse() * best.tail<3>();
    bias = {rest.x(), rest.y(), rest.z()};
    calibrated = true;
    return true;
  }

  /** @brief A calibrated reading. */
  Coord3D apply(const Coord3D& gyro) const
  {
    const Eigen::Vector3d r
        = shape * Eigen::Vector3d{gyro.x - bias.x, gyro.y - bias.y, gyro.z - bias.z};
    return {r.x(), r.y(), r.z()};
  }

private:
  // How it works
  //
  // A direction v that stays still in the room changes by -(rate x v) in the
  // axes of a device that turns. With rate = shape * reading - offset, this is
  // linear in the 9 numbers of `shape` and the 3 of the offset, so fit() finds
  // them by least squares.
  //
  // v is calibrated, and its calibration is only known in fit(). However, it is
  // an affine function of the raw direction. The equations only need the 16
  // products of (turned, time) and (raw direction, 1), and the change of the raw
  // direction. As in ImuCalibration, the class keeps the sums of these 19
  // numbers multiplied two by two, and does not need the readings.

  using Matrix12d = Eigen::Matrix<double, 12, 12>;
  using Vector12d = Eigen::Matrix<double, 12, 1>;
  using Terms = Eigen::Matrix<double, 19, 1>;

  static constexpr double longestPause = 0.25;
  /**
   * Shorter steps bring little precision and take more time. In longer ones, the
   * direction no longer changes in a straight line.
   */
  static constexpr double shortestStep = 0.05;
  static constexpr std::size_t fewestSteps = 50;

  Eigen::Matrix<double, 19, 19> sums = Eigen::Matrix<double, 19, 19>::Zero();
  std::size_t steps = 0;
  bool started = false;
  /** First direction. The others count from it, which keeps the terms small. */
  Eigen::Vector3d origin = Eigen::Vector3d::Zero();
  Eigen::Vector3d previousDirection = Eigen::Vector3d::Zero();
  Eigen::Vector3d previousGyro = Eigen::Vector3d::Zero();

  // The step in progress.
  Eigen::Vector3d stepStart = Eigen::Vector3d::Zero();
  Eigen::Vector3d turned = Eigen::Vector3d::Zero();
  double elapsed = 0.0;

  void startStep(const Eigen::Vector3d& direction)
  {
    stepStart = direction;
    turned.setZero();
    elapsed = 0.0;
  }

  void endStep(const Eigen::Vector3d& direction)
  {
    Eigen::Vector4d turn, middle;
    turn << turned, elapsed;
    middle << 0.5 * (stepStart + direction) - origin, 1.0;
    const Eigen::Matrix4d products = middle * turn.transpose();
    Terms terms;
    terms << Eigen::Map<const Eigen::Matrix<double, 16, 1>>(products.data()),
        direction - stepStart;
    sums.noalias() += terms * terms.transpose();
    ++steps;
  }
};
}
