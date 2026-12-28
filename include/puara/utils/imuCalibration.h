/**
 * @file imuCalibration.h
 * @brief Calibration of the accelerometer, the gyroscope, and the magnetometer
 * of any IMU, from one movement.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/structs.h>
#include <puara/utils/ellipsoidCalibration.h>
#include <puara/utils/gyroAlignment.h>
#include <puara/utils/includeEigen.h>
#include <puara/utils/rotation.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace puara_gestures::utils
{

/**
 * @class ImuCalibration
 * @brief Calibrates the three sensors of an IMU together, whatever their axes and
 * their units are.
 *
 * @details An orientation filter needs three sensors that agree with each other,
 * and that use the same right-handed axes. Many chips have other axes for one of
 * their sensors. Furthermore, a heading multiplies the errors of the sensors. In
 * Montreal the magnetic field points down by about 70 degrees, so an error of
 * 1 degree in the magnetometer or in the accelerometer can turn the heading by
 * almost 3 degrees. This class corrects:
 * @li the hard iron and the soft iron of the magnetometer, with an
 *     @ref EllipsoidCalibration
 * @li the offset and the scale of the accelerometer, with another one
 * @li the turn between the axes of these two sensors. The angle between gravity
 *     and the magnetic field is the same in every pose, and the class looks for
 *     the turn that makes it so.
 * @li the axes, the unit, and the offset of the gyroscope, with a
 *     @ref GyroAlignment
 *
 * The axes of each sensor can have any order and any sign. The calibrated
 * readings use the axes of the accelerometer. When these axes are left-handed,
 * the X axis is reversed. `mount()` changes them to the axes of the instrument.
 *
 * Turn the device slowly in every direction, upside down included, while
 * `add()` receives its readings. Stay away from metal furniture and speakers.
 * Then call `fit()`, which refuses a calibration that would be bad. The members
 * `error` and `uncertainty` of `magn`, `accl`, `gyro`, and of this class tell
 * why:
 * @li `accl.error` or `gyro.error` is large when the movement is too fast.
 * @li `magn.error` is large near metal.
 * @li `uncertainty` is large when the readings miss some directions.
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::utils::ImuCalibration calibration;
 *
 * // while the performer turns the instrument in every direction:
 * calibration.add(readImu(), secondsSinceLastReading);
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
 * filter.update(imu); // the gyroscope is in radians per second
 * @endcode
 *
 * @ref ImuCalibrationGuide leads a performer through these steps. `save()`
 * returns the calibration as an array of numbers, and `restore()` takes it back
 * after a restart.
 *
 * A sensor that only reads (0, 0, 0) is missing, and the class calibrates the
 * others. Without a magnetometer, the gyroscope is compared with gravity. This
 * is less precise, because the accelerometer also feels the movement of the hand.
 * When the gyroscope reads degrees or radians per second, the class then keeps
 * the scale from the factory, and only corrects the axes and the offset.
 *
 * The readings cannot show everything:
 * @li The accelerometer has to be positive on the axis that points up. The
 *     gyroscope has to count the turns that are counterclockwise seen from the
 *     tip of the axis as positive.
 * @li The accelerometer and the gyroscope have to be both right-handed or both
 *     left-handed, which is the case when they are in the same chip.
 * @li A sensor that reaches the limit of its range during a gesture needs
 *     another setting in its driver.
 *
 * @note Declare the calibration as a global or a static variable. It takes
 * 7.6 kB, and `fit()` needs another 4 kB of stack on an ESP32. An Arduino sketch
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
  /** @brief Calibration of the gyroscope, in the axes of the magnetometer. */
  GyroAlignment gyro;
  /**
   * @brief Set it to true south of the magnetic equator, where the magnetic
   * field points up. It tells a magnetometer with reversed axes from a right one.
   *
   * Within about 6 degrees of horizontal (near the magnetic equator), the field
   * cannot tell them apart. `fit()` then expects a magnetometer with right-handed
   * axes. If the heading is half a turn off, the magnetometer has other axes.
   */
  bool southernHemisphere = false;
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
   * @brief Reading of the gyroscope at rest, which `apply()` removes. It changes
   * with the temperature, and @ref GyroCalibration can measure it again.
   */
  Coord3D gyroBias{};
  /**
   * @brief Unit and scale of the gyroscope, and turn to the accelerometer axes.
   * It gives radians per second.
   */
  Eigen::Matrix3d gyroShape = Eigen::Matrix3d::Identity();
  /**
   * @brief Angle at which the magnetic field points down, in degrees. It is
   * negative in the southern hemisphere, where the field points up.
   *
   * It is a good check of the calibration, because it depends on the place
   * only: about 70 in Montreal, and 0 near the equator.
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
   * @brief Add one sample to the next `fit()`, in any unit.
   *
   * A magnetometer that is slower than the loop repeats its reading. These
   * samples only count for the gyroscope.
   * @param imu Reading of the sensors, without any correction.
   * @param seconds Time since the previous sample. Measure it, because an error
   *        of 1 % in the time gives an error of 1 % in the gyroscope.
   */
  void add(const Imu9Axis& imu, double seconds)
  {
    if(!hasMagn && !isZero(imu.magn))
    {
      clear(); // samples from before the first reading of the magnetometer
      hasMagn = true;
    }
    hasGyro = hasGyro || !isZero(imu.gyro);
    gyro.add(hasMagn ? imu.magn : imu.accl, imu.gyro, seconds);
    if(!hasMagn)
    {
      accl.add(imu.accl);
      return;
    }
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
  std::size_t count() const { return hasMagn ? magn.count() : accl.count(); }

  /** @brief Forget the samples and start again. The calibration stays. */
  void clear()
  {
    accl.clear();
    magn.clear();
    gyro.clear();
    sums.setZero();
    hasMagn = false;
    hasGyro = false;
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
    const bool magnFits = !hasMagn || magn.fit();
    if(!acclFits || !magnFits)
    {
      return false;
    }

    // From the axes of the sensor that the gyroscope is compared with to those
    // of the accelerometer.
    Eigen::Matrix3d turn = Eigen::Matrix3d::Identity();
    double slope = 0.0;
    if(hasMagn && !align(turn, slope))
    {
      return false;
    }
    if(hasGyro && !gyro.fit(hasMagn ? magn : accl))
    {
      return false;
    }

    // Gravity gives the axes of a gyroscope well. Its scale is better from the
    // factory, because the accelerometer also feels the hand.
    const Eigen::Matrix3d rate = hasMagn ? gyro.shape : withFactoryScale(gyro.shape);

    // The gyroscope shows whether the axes are left-handed. Its rate then changes
    // sign as well, because a mirror reverses the direction of a turn.
    const bool leftHanded = hasGyro && rate.determinant() < 0.0;
    const double hand = leftHanded ? -1.0 : 1.0;
    const Eigen::Matrix3d toRightHand = Eigen::Vector3d{hand, 1.0, 1.0}.asDiagonal();
    // The field points down in the north, where the slope is negative.
    const double side = std::abs(slope) < flattest                 ? hand
                        : (slope > 0.0) == southernHemisphere ? 1.0
                                                              : -1.0;

    acclBias = accl.bias;
    acclShape = toRightHand * accl.shape;
    magnBias = hasMagn ? magn.bias : Coord3D{};
    magnShape = hasMagn ? Eigen::Matrix3d(side * toRightHand * turn * magn.shape)
                        : Eigen::Matrix3d(Eigen::Matrix3d::Identity());
    gyroBias = hasGyro ? gyro.bias : Coord3D{};
    gyroShape = hasGyro ? Eigen::Matrix3d(hand * toRightHand * turn * rate)
                        : Eigen::Matrix3d(Eigen::Matrix3d::Identity());
    inclination
        = -side * std::asin(std::clamp(slope, -1.0, 1.0)) / rotation_math::deg;
    calibrated = true;
    return true;
  }

  /**
   * @brief A calibrated sample, with the gyroscope in radians per second.
   *
   * An accelerometer or a magnetometer that reads (0, 0, 0) has no reading, and
   * the orientation filters expect the same value.
   */
  Imu9Axis apply(const Imu9Axis& imu) const
  {
    return {
        isZero(imu.accl) ? Coord3D{} : correct(imu.accl, acclBias, acclShape),
        correct(imu.gyro, gyroBias, gyroShape),
        isZero(imu.magn) ? Coord3D{} : correct(imu.magn, magnBias, magnShape)};
  }

  /**
   * @brief Give the calibrated readings in the axes of the instrument.
   *
   * Call it after `fit()`, with the member `rotation` of a @ref NeutralPose that
   * learned the level pose and the front from calibrated readings:
   * @code{.cpp}
   * // the instrument lies flat, at rest:
   * mounting.setLevel(calibration.apply(readImu()).accl);
   * // its front is raised by 30 degrees or so:
   * mounting.setFront(calibration.apply(readImu()).accl);
   * calibration.mount(mounting.rotation);
   * @endcode
   * The next successful `fit()` returns to the axes of the accelerometer.
   * @param rotation Rotation from the current axes to those of the instrument.
   */
  void mount(const Quaternion& rotation)
  {
    const Eigen::Matrix3d turn
        = Eigen::Quaterniond(rotation.w, rotation.x, rotation.y, rotation.z)
              .toRotationMatrix();
    acclShape = turn * acclShape;
    magnShape = turn * magnShape;
    gyroShape = turn * gyroShape;
  }

  // --- Storage -------------------------------------------------------------

  /** @brief The numbers of a calibration, for `save()` and `restore()`. */
  using Values = std::array<double, 37>;

  /**
   * @brief The whole calibration, to keep it in a file or in the flash memory.
   *
   * The order is `acclBias`, `acclShape`, `gyroBias`, `gyroShape`, `magnBias`,
   * `magnShape`, and `inclination`. A bias is x, y, z, and a matrix is its three
   * rows, one after the other.
   */
  Values save() const
  {
    Values values;
    double* next = values.data();
    write(next, acclBias, acclShape);
    write(next, gyroBias, gyroShape);
    write(next, magnBias, magnShape);
    *next = inclination;
    return values;
  }

  /**
   * @brief Take back a calibration from `save()`.
   * @return False when the values are not a calibration (an empty memory, for
   *         example), which changes nothing.
   */
  bool restore(const Values& values)
  {
    if(!std::all_of(
           values.begin(), values.end(), [](double v) { return std::isfinite(v); }))
    {
      return false;
    }
    Result accel, rate, field;
    const double* next = values.data();
    if(!read(next, accel) || !read(next, rate) || !read(next, field))
    {
      return false;
    }
    acclBias = accel.bias;
    acclShape = accel.shape;
    gyroBias = rate.bias;
    gyroShape = rate.shape;
    magnBias = field.bias;
    magnShape = field.shape;
    inclination = *next;
    calibrated = true;
    return true;
  }

  // --- Use -----------------------------------------------------------------

  /**
   * @brief True when a magnet or steel near the device changes the magnetic
   * field, so that the heading would be wrong.
   *
   * It compares the field to the one of the calibration, seen from the side: its
   * horizontal part and its vertical part. A magnet that only turns the field
   * about the vertical stays hidden. Give a reading of (0, 0, 0) to the
   * orientation filter while it is true, and the filter follows the gyroscope.
   * The heading then drifts slowly, until the field is right again.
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
  /** Sine of the inclination below which the field does not show its side. */
  static constexpr double flattest = 0.1;

  Eigen::Matrix<double, 16, 16> sums = Eigen::Matrix<double, 16, 16>::Zero();
  /** First readings. The products count from them, which keeps them small. */
  Eigen::Vector3d acclOrigin = Eigen::Vector3d::Zero();
  Eigen::Vector3d magnOrigin = Eigen::Vector3d::Zero();

  bool hasMagn = false;
  bool hasGyro = false;

  static bool isZero(const Coord3D& v) { return v.x == 0.0 && v.y == 0.0 && v.z == 0.0; }

  static Coord3D
  correct(const Coord3D& reading, const Coord3D& bias, const Eigen::Matrix3d& shape)
  {
    const Eigen::Vector3d r
        = shape
          * Eigen::Vector3d{reading.x - bias.x, reading.y - bias.y, reading.z - bias.z};
    return {r.x(), r.y(), r.z()};
  }

  struct Result
  {
    Coord3D bias;
    Eigen::Matrix3d shape;
  };

  static void write(double*& next, const Coord3D& bias, const Eigen::Matrix3d& shape)
  {
    for(const double v : {bias.x, bias.y, bias.z})
    {
      *next++ = v;
    }
    for(int i = 0; i < 9; ++i)
    {
      *next++ = shape(i / 3, i % 3);
    }
  }

  /** @return False when the matrix cannot be one of a calibration. */
  static bool read(const double*& next, Result& result)
  {
    result.bias = {next[0], next[1], next[2]};
    next += 3;
    for(int i = 0; i < 9; ++i)
    {
      result.shape(i / 3, i % 3) = *next++;
    }
    return result.shape.determinant() != 0.0;
  }

  static Affine
  affine(const EllipsoidCalibration& calibration, const Eigen::Vector3d& origin)
  {
    const Coord3D& b = calibration.bias;
    Affine result;
    result << calibration.shape,
        calibration.shape * (origin - Eigen::Vector3d{b.x, b.y, b.z});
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
   * Finds the turn from the axes of the magnetometer to those of the
   * accelerometer, and the slope of the field.
   */
  bool align(Eigen::Matrix3d& turn, double& slope)
  {
    const Affine toUp = affine(accl, acclOrigin);
    const Affine toField = affine(magn, magnOrigin);
    turn = firstTurn(toUp, toField);
    if(!refine(turn, slope, toUp, toField))
    {
      return false;
    }
    if(std::abs(slope) > steepest)
    {
      uncertainty = 1.0;
    }
    return error <= maxError && uncertainty <= maxUncertainty;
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
    return withoutStretch(matrix);
  }

  /** The closest rotation to a matrix, or the closest mirrored one. */
  static Eigen::Matrix3d withoutStretch(const Eigen::Matrix3d& matrix)
  {
    const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> stretch(
        matrix.transpose() * matrix);
    return matrix * stretch.operatorInverseSqrt();
  }

  static Eigen::Matrix3d withFactoryScale(const Eigen::Matrix3d& shape)
  {
    const double scale = std::cbrt(std::abs(shape.determinant()));
    for(const double unit : {1.0, rotation_math::deg})
    {
      if(scale > 0.8 * unit && scale < 1.25 * unit)
      {
        return unit * withoutStretch(shape);
      }
    }
    return shape; // counts of the sensor, or another unit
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
