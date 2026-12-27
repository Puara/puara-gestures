/**
 * @file imuCalibration.h
 * @brief Calibration of the magnetometer and the accelerometer of an IMU, from
 * one movement.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/ellipsoidCalibration.h>
#include <puara/utils/includeEigen.h>
#include <puara/utils/rotation.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace puara_gestures::utils
{

/**
 * @class ImuCalibration
 * @brief Calibrates the magnetometer and the accelerometer of an IMU together,
 * for a precise heading.
 *
 * @details A heading depends on both sensors, and it multiplies their errors.
 * In Montreal the magnetic field points down by about 70 degrees, so an error
 * of 1 degree in one of the sensors can turn the heading by almost 3 degrees.
 * This class corrects three errors:
 * @li the hard iron and the soft iron of the magnetometer, with an
 *     @ref EllipsoidCalibration
 * @li the offset and the scale of the accelerometer, with another one
 * @li the turn between the axes of the two sensors. The angle between gravity
 *     and the magnetic field is the same in every pose, and the class looks for
 *     the turn that makes it so.
 *
 * The third correction works for any angle, so it also brings the magnetometer
 * to the axes of the accelerometer when the chip gives them another order. The
 * axes of both sensors have to be right-handed (check `inclination`).
 *
 * Turn the device slowly in every direction, upside down included, while
 * `add()` receives its readings. Stay away from metal furniture and speakers.
 * Then call `fit()`, which refuses a calibration that would be bad. The members
 * `error` and `uncertainty` of `magn`, of `accl`, and of this class tell why:
 * @li `accl.error` is large when the movement is too fast.
 * @li `magn.error` is large near metal.
 * @li `uncertainty` is large when the readings miss some directions.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::ImuCalibration calibration;
 *
 * // while the performer turns the instrument in every direction:
 * calibration.add(readImu());
 *
 * // then, once:
 * if (!calibration.fit()) {
 *   Serial.println("Try again, slowly and in more directions.");
 * }
 *
 * // on every reading:
 * puara_gestures::Imu9Axis imu = calibration.apply(readImu());
 * if (calibration.disturbed(imu.magn, filter.quaternion)) {
 *   imu.magn = {}; // a speaker is near: follow the gyroscope for now
 * }
 * filter.update(imu);
 * @endcode
 *
 * The class does not store the readings. To restore a calibration after a
 * restart, save the members `acclBias`, `acclShape`, `magnBias`, `magnShape`,
 * and `inclination`. The gyroscope has its own calibration,
 * @ref GyroCalibration.
 *
 * @note Declare the calibration as a global or a static variable. It takes
 * 4.4 kB, and `fit()` needs another 4 kB of stack on an ESP32. An Arduino sketch
 * has 8 kB of stack, so a calibration declared inside `loop()` restarts the
 * board. Call `fit()` from `loop()` or from a task with enough stack.
 *
 * @ingroup puara_gestures_utils
 */
class ImuCalibration
{
public:
  // --- Configuration -------------------------------------------------------

  /**
   * @brief Calibration of the accelerometer alone. Its limits can be changed,
   * and its `radius` is the value that gravity has after `apply()` (1 by
   * default, 9.81 for m/s²).
   */
  EllipsoidCalibration accl;
  /** @brief Calibration of the magnetometer alone, in the axes of its chip. */
  EllipsoidCalibration magn;
  /** @brief Largest `error` that `fit()` accepts. */
  double maxError = 0.05;
  /** @brief Largest `uncertainty` that `fit()` accepts. */
  double maxUncertainty = 0.01;
  /**
   * @brief Difference from the calibrated field that `disturbed()` accepts, as
   * a share of its strength. The field changes by some percent from one place to
   * another in a building, so a low value can discard good readings.
   */
  double maxDisturbance = 0.1;

  // --- Results -------------------------------------------------------------

  /** @brief Offset of the accelerometer, which `apply()` removes. */
  Coord3D acclBias{};
  /** @brief Correction of the scale of the accelerometer. */
  Eigen::Matrix3d acclShape = Eigen::Matrix3d::Identity();
  /** @brief Hard iron of the magnetometer, which `apply()` removes. */
  Coord3D magnBias{};
  /** @brief Soft iron of the magnetometer, and turn to the accelerometer axes. */
  Eigen::Matrix3d magnShape = Eigen::Matrix3d::Identity();
  /**
   * @brief Angle at which the magnetic field points down, in degrees.
   *
   * It is a good check of the calibration, because it depends on the place
   * only: about 70 in Montreal, 0 near the equator, and negative in the
   * southern hemisphere. The opposite sign means that the axes of one sensor
   * are not right-handed.
   */
  double inclination = 0.0;
  /** @brief True once `fit()` has accepted a calibration. */
  bool calibrated = false;
  /**
   * @brief How much the angle between gravity and the magnetic field changes
   * from one reading to the next (root mean square), 0.02 for about 1 degree.
   */
  double error = 0.0;
  /**
   * @brief Expected error of the turn between the two sensors, 0.01 for about
   * half a degree. It is 1 when the readings do not show this turn, which also
   * happens near the magnetic poles.
   */
  double uncertainty = 0.0;

  // --- Calibration ---------------------------------------------------------

  /**
   * @brief Add one sample to the next `fit()`, in any unit. The gyroscope is
   * not used.
   *
   * A sample with the same magnetometer reading as the previous one is ignored,
   * because it comes from a loop that is faster than the sensor.
   */
  void add(const Imu9Axis& imu)
  {
    if(!magn.add(imu.magn))
    {
      return;
    }
    accl.add(imu.accl);
    const Eigen::Vector3d a{imu.accl.x, imu.accl.y, imu.accl.z};
    const Eigen::Vector3d m{imu.magn.x, imu.magn.y, imu.magn.z};
    if(count() == 1)
    {
      acclOrigin = a;
      magnOrigin = m;
    }
    Eigen::Vector4d fromAccl, fromMagn;
    fromAccl << a - acclOrigin, 1.0;
    fromMagn << m - magnOrigin, 1.0;
    const Eigen::Matrix4d all = fromAccl * fromMagn.transpose();
    const Eigen::Map<const Products> products(all.data());
    sums.noalias() += products * products.transpose();
  }

  /** @brief Number of samples that the next `fit()` will use. */
  std::size_t count() const { return magn.count(); }

  /** @brief Forget the samples and start again. The calibration stays. */
  void clear()
  {
    accl.clear();
    magn.clear();
    sums.setZero();
  }

  /**
   * @brief Compute the calibration from the samples added since `clear()`.
   *
   * It can be called several times while the samples come in, to stop as soon as
   * they are enough. More samples make the calibration more precise.
   * @return True when the calibration is good. Otherwise the previous one stays.
   */
  bool fit()
  {
    error = 0.0;
    uncertainty = 1.0;
    // Both are called, so that both tell what is wrong.
    const bool acclFits = accl.fit();
    const bool magnFits = magn.fit();
    if(!acclFits || !magnFits)
    {
      return false;
    }

    const Affine toUp = affine(accl, acclOrigin);
    const Affine toField = affine(magn, magnOrigin);
    Eigen::Matrix3d turn = firstTurn(toUp, toField);
    double slope = 0.0;
    if(!refine(turn, slope, toUp, toField))
    {
      return false;
    }
    if(std::abs(slope) > steepest)
    {
      uncertainty = 1.0;
      return false;
    }
    if(error > maxError || uncertainty > maxUncertainty)
    {
      return false;
    }

    acclBias = accl.bias;
    acclShape = accl.shape;
    magnBias = magn.bias;
    magnShape = turn * magn.shape;
    inclination = -std::asin(std::clamp(slope, -1.0, 1.0)) / rotation_math::deg;
    calibrated = true;
    return true;
  }

  /** @brief A calibrated sample. The gyroscope stays the same. */
  Imu9Axis apply(const Imu9Axis& imu) const
  {
    return {
        correct(imu.accl, acclBias, acclShape), imu.gyro,
        correct(imu.magn, magnBias, magnShape)};
  }

  /**
   * @brief True when a magnet or steel near the device changes the magnetic
   * field, so that the heading would be wrong.
   *
   * It compares the field to the one of the calibration, seen from the side: its
   * horizontal part and its vertical part. A magnet that only turns the field
   * about the vertical stays hidden. Give a reading of (0, 0, 0) to the orientation filter while
   * it is true, and the filter follows the gyroscope. The heading then drifts
   * slowly, until the field is right again.
   *
   * A stage with a lot of steel can change the field everywhere. Calibrate the
   * device there, or raise `maxDisturbance`.
   * @param field Magnetometer reading after `apply()`.
   * @param orientation Member `quaternion` of the orientation filter.
   * @return False before the first calibration.
   */
  bool disturbed(const Coord3D& field, const Quaternion& orientation) const
  {
    using namespace rotation_math;
    if(!calibrated)
    {
      return false;
    }
    // The filter only knows the direction of up for sure, so the heading of the
    // field does not count.
    const Coord3D seen = scale(rotate(orientation, field), 1.0 / magn.radius);
    const double horizontal = std::hypot(seen.x, seen.y) - std::cos(inclination * deg);
    const double vertical = seen.z + std::sin(inclination * deg);
    return std::hypot(horizontal, vertical) > maxDisturbance;
  }

private:
  // The turn between the sensors
  //
  // In every pose, up' * turn * field is the same number, the slope of the field
  // (the sine of its angle with the horizon). `up` and `field` are calibrated
  // readings, and they are only known at the end, in fit(). However, they are
  // affine functions of the raw readings, so up' * M * field is a weighted sum of
  // the 16 products of (accelerometer, 1) and (magnetometer, 1), for any matrix
  // M. add() therefore keeps the sums of these products, taken two by two, and
  // fit() finds the turn by least squares without the samples.

  /** The 16 products, or their weights. */
  using Products = Eigen::Matrix<double, 16, 1>;
  /** Turns a raw reading followed by 1 into a calibrated one, of length 1. */
  using Affine = Eigen::Matrix<double, 3, 4>;

  /**
   * Sine of the largest inclination, 84 degrees. Closer to the magnetic poles, a
   * vertical field shows no heading.
   */
  static constexpr double steepest = 0.995;

  Eigen::Matrix<double, 16, 16> sums = Eigen::Matrix<double, 16, 16>::Zero();
  /** First readings. The products count from them, which keeps them small. */
  Eigen::Vector3d acclOrigin = Eigen::Vector3d::Zero();
  Eigen::Vector3d magnOrigin = Eigen::Vector3d::Zero();

  static Coord3D
  correct(const Coord3D& reading, const Coord3D& bias, const Eigen::Matrix3d& shape)
  {
    const Eigen::Vector3d r
        = shape
          * Eigen::Vector3d{reading.x - bias.x, reading.y - bias.y, reading.z - bias.z};
    return {r.x(), r.y(), r.z()};
  }

  static Affine
  affine(const EllipsoidCalibration& calibration, const Eigen::Vector3d& origin)
  {
    const Coord3D& b = calibration.bias;
    Affine result;
    result << calibration.shape, calibration.shape * (origin - Eigen::Vector3d{b.x, b.y, b.z});
    return result / calibration.radius;
  }

  /** Weights of the products in up' * matrix * field. */
  static Products
  weights(const Affine& toUp, const Eigen::Matrix3d& matrix, const Affine& toField)
  {
    const Eigen::Matrix4d all = toUp.transpose() * matrix * toField;
    return Eigen::Map<const Products>(all.data());
  }

  /** Weights of the slope, which is multiplied by the product 1 * 1. */
  static Products slopeWeights() { return -Products::Unit(15); }

  /**
   * Least squares matrix of N terms, where `term(i)` returns the weights of one
   * of them. It works on one term at a time, to need little memory.
   */
  template <int N, typename Term>
  Eigen::Matrix<double, N, N> squaresOf(const Term& term) const
  {
    Eigen::Matrix<double, N, N> squares;
    for(int i = 0; i < N; ++i)
    {
      const Products summed = sums * term(i);
      for(int j = 0; j < N; ++j)
      {
        squares(j, i) = summed.dot(term(j));
      }
    }
    return squares;
  }

  /**
   * A turn close to the right one, from any angle. It is the best matrix of any
   * kind (the smallest eigenvector of the least squares), made into a rotation.
   */
  Eigen::Matrix3d firstTurn(const Affine& toUp, const Affine& toField) const
  {
    // The nine numbers of the matrix, and the slope.
    const auto term = [&](int i) -> Products {
      if(i == 9)
      {
        return slopeWeights();
      }
      Eigen::Matrix3d one = Eigen::Matrix3d::Zero();
      one(i) = 1.0;
      return weights(toUp, one, toField);
    };
    const Eigen::SelfAdjointEigenSolver<Eigen::Matrix<double, 10, 10>> solver(
        squaresOf<10>(term));
    const Eigen::Matrix<double, 10, 1> best = solver.eigenvectors().col(0);
    Eigen::Matrix3d matrix = Eigen::Map<const Eigen::Matrix3d>(best.data());
    if(matrix.determinant() < 0.0)
    {
      matrix = -matrix; // the opposite is as good, and only one can be a rotation
    }
    const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> stretch(
        matrix.transpose() * matrix);
    return matrix * stretch.operatorInverseSqrt();
  }

  /**
   * Adds the small turn that brings the readings the closest to the same slope,
   * and sets `slope`, `error` and `uncertainty`. The first turn is not the best
   * one, because it was a matrix of any kind.
   */
  bool refine(
      Eigen::Matrix3d& turn, double& slope, const Affine& toUp, const Affine& toField)
  {
    // The current turn, a small turn about each axis, and the slope.
    const auto term = [&](int i) -> Products {
      if(i == 0)
      {
        return weights(toUp, turn, toField);
      }
      if(i == 4)
      {
        return slopeWeights();
      }
      const Eigen::Vector3d axis = Eigen::Vector3d::Unit(i - 1);
      Eigen::Matrix3d turned;
      for(int j = 0; j < 3; ++j)
      {
        turned.col(j) = axis.cross(turn.col(j));
      }
      return weights(toUp, turned, toField);
    };
    const Eigen::Matrix<double, 5, 5> squares = squaresOf<5>(term);
    const Eigen::Vector4d target = -squares.col(0).tail<4>();
    const Eigen::LDLT<Eigen::Matrix4d> solver(squares.bottomRightCorner<4, 4>());
    if(!(solver.vectorD().minCoeff() > 1e-9 * double(count())))
    {
      return false; // no turn fits better than another
    }
    const Eigen::Vector4d best = solver.solve(target);

    const Eigen::Vector3d small = best.head<3>();
    const double angle = small.norm();
    if(angle > 0.0)
    {
      turn = Eigen::AngleAxisd(angle, small / angle).toRotationMatrix() * turn;
    }
    slope = best[3];

    const double residual = std::max(0.0, squares(0, 0) - best.dot(target));
    error = std::sqrt(residual / double(count()));
    const Eigen::Matrix4d inverse = solver.solve(Eigen::Matrix4d::Identity());
    const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> spread(
        inverse.topLeftCorner<3, 3>(), Eigen::EigenvaluesOnly);
    uncertainty = std::min(
        1.0, error * std::sqrt(std::max(0.0, spread.eigenvalues().maxCoeff())));
    return true;
  }
};
}
