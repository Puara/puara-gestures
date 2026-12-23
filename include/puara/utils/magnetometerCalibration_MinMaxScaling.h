/**
* @file magnetometerCalibration_MinMaxScaling.h
* @brief Embedded-friendly magnetometer calibration helper.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Charles Bicari (2026)
*/

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <puara/structs.h>
#include <puara/utils/includeEigen.h>


namespace puara_gestures::utils
{

/**
 * @class Embedded_Magnetometer_Calibration
 * @brief Embedded-friendly magnetometer calibration helper.
 *
 * @details This implementation preserves the same public API as the desktop
 * calibration path, but avoids heavy dynamic Eigen workloads by using a
 * simplified hard-iron / soft-iron estimate and a fixed sample count.
 *
 * Example:
 * @code{.cpp}
 *   puara_gestures::utils::Embedded_Magnetometer_Calibration calibrator(100);
 *   std::vector<puara_gestures::Coord3D> samples;
 *
 *   // fill samples with raw magnetometer readings collected during motion
 *   // e.g. from a 3-axis magnetometer on a wearable sensor.
 *   samples.push_back({0.3, 0.1, 0.5});
 *   samples.push_back({-0.2, 0.4, 0.6});
 *   // ... collect more samples until you have enough data
 *
 *   if (calibrator.generateMagnetometerMatrices(samples.data(), samples.size())) {
 *       puara_gestures::Imu9Axis imu;
 *       imu.magn = samples[0];
 *       calibrator.applyMagnetometerCalibration(imu);
 *       // calibrator.myCalIMU.magn now holds the calibrated reading
 *   }
 * @endcode
 *
 * Collect the samples while turning the device through as many orientations
 * as possible, so each axis reaches its minimum and its maximum.
 */
class Embedded_Magnetometer_Calibration
{
public:
  /** @brief Default number of samples the calibration uses. */
  static constexpr size_t MaxSamples = 512;

  /**
   * @brief Output of `applyMagnetometerCalibration()`. Only its `magn` member
   * is written.
   */
  Imu9Axis myCalIMU;
  /**
   * @brief Storage, reserved for `maxSamples` readings, where the caller can
   * collect raw magnetometer samples. The class does not fill it.
   */
  std::vector<Coord3D> rawMagData;
  /**
   * @brief Soft-iron correction (a 3x3 matrix applied after the bias is
   * removed). The identity until a calibration succeeds.
   */
  Eigen::MatrixXd softIronMatrix;
  /** @brief Hard-iron bias (the centre of the readings), removed first. Zero until a calibration succeeds. */
  Eigen::VectorXd hardIronBias;
  /**
   * @brief When true, `applyMagnetometerCalibration()` scales each reading to
   * the length `calibrationRadius`. A successful calibration sets it to true.
   */
  bool enforceRadialEqualization = false;
  /** @brief Length of the calibrated readings (default 1). */
  double calibrationRadius = 1.0;
  /** @brief Largest number of samples `generateMagnetometerMatrices()` reads. */
  size_t maxSamples = MaxSamples;

  /** @brief Construct a calibrator that uses up to `MaxSamples` samples. */
  Embedded_Magnetometer_Calibration()
      : rawMagData()
      , softIronMatrix(3, 3)
      , hardIronBias(3)
      , enforceRadialEqualization(false)
      , calibrationRadius(1.0)
      , maxSamples(MaxSamples)
  {
    rawMagData.reserve(maxSamples);
    softIronMatrix.setIdentity();
    hardIronBias.setZero();
  }

  /**
   * @brief Construct a calibrator that uses up to `sampleCount` samples.
   * @param sampleCount Largest number of samples to read (at least 1).
   */
  explicit Embedded_Magnetometer_Calibration(size_t sampleCount)
      : rawMagData()
      , softIronMatrix(3, 3)
      , hardIronBias(3)
      , enforceRadialEqualization(false)
      , calibrationRadius(1.0)
      , maxSamples(sampleCount > 0 ? sampleCount : 1)
  {
    rawMagData.reserve(maxSamples);
    softIronMatrix.setIdentity();
    hardIronBias.setZero();
  }

  /**
   * @brief Calibrate the magnetometer reading of a sample into `myCalIMU.magn`.
   * @param myRawIMU Sample whose `magn` member holds the raw reading. It is
   *        not modified.
   */
  void applyMagnetometerCalibration(const Imu9Axis& myRawIMU)
  {
    myCalIMU.magn.x = softIronMatrix(0, 0) * (myRawIMU.magn.x - hardIronBias(0))
                      + softIronMatrix(0, 1) * (myRawIMU.magn.y - hardIronBias(1))
                      + softIronMatrix(0, 2) * (myRawIMU.magn.z - hardIronBias(2));

    myCalIMU.magn.y = softIronMatrix(1, 0) * (myRawIMU.magn.x - hardIronBias(0))
                      + softIronMatrix(1, 1) * (myRawIMU.magn.y - hardIronBias(1))
                      + softIronMatrix(1, 2) * (myRawIMU.magn.z - hardIronBias(2));

    myCalIMU.magn.z = softIronMatrix(2, 0) * (myRawIMU.magn.x - hardIronBias(0))
                      + softIronMatrix(2, 1) * (myRawIMU.magn.y - hardIronBias(1))
                      + softIronMatrix(2, 2) * (myRawIMU.magn.z - hardIronBias(2));

    // Optional radial equalization to enforce a consistent magnitude across orientations
    // based off calibrationRadius.
    if(enforceRadialEqualization)
    {
      Eigen::Vector3d calibrated{
          myCalIMU.magn.x,
          myCalIMU.magn.y,
          myCalIMU.magn.z,
      };
      double r = calibrated.norm();
      if(r > std::numeric_limits<double>::epsilon())
      {
        double scale = calibrationRadius / r;
        calibrated *= scale;
        myCalIMU.magn.x = calibrated(0);
        myCalIMU.magn.y = calibrated(1);
        myCalIMU.magn.z = calibrated(2);
      }
    }
  }

  /**
   * @brief Compute the hard-iron bias and the soft-iron scaling from raw samples.
   *
   * The bias is the centre between the minimum and the maximum of each axis,
   * and the scaling gives the three axes the same range, then the length
   * `calibrationRadius` on average.
   * @param samples Raw magnetometer readings.
   * @param count Number of readings. Only the first `maxSamples` are used.
   * @return 1 on success, 0 when there are no samples or they have no spread
   *         (the previous calibration then stays).
   */
  int generateMagnetometerMatrices(const Coord3D* samples, size_t count)
  {
    if(samples == nullptr || count == 0)
    {
      return 0;
    }

    const size_t sampleCount = std::min(count, maxSamples);

    Eigen::Vector3d minVals(
        std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::infinity());
    Eigen::Vector3d maxVals(
        -std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity());

    for(size_t i = 0; i < sampleCount; ++i)
    {
      const Eigen::Vector3d sample(samples[i].x, samples[i].y, samples[i].z);
      minVals = minVals.cwiseMin(sample);
      maxVals = maxVals.cwiseMax(sample);
    }

    Eigen::Vector3d bias = (minVals + maxVals) * 0.5;
    Eigen::Vector3d range = (maxVals - minVals).cwiseMax(1e-6);

    Eigen::Vector3d invRange = range.cwiseInverse();
    double meanInvRange = invRange.mean();
    Eigen::Vector3d normalizedScale = invRange / meanInvRange;

    Eigen::Matrix3d soft = normalizedScale.asDiagonal();

    double radiusSum = 0.0;
    for(size_t i = 0; i < sampleCount; ++i)
    {
      Eigen::Vector3d corrected{
          samples[i].x - bias(0),
          samples[i].y - bias(1),
          samples[i].z - bias(2),
      };
      radiusSum += (soft * corrected).norm();
    }

    double meanRadius = radiusSum / static_cast<double>(sampleCount);
    if(meanRadius <= 1e-9)
    {
      return 0;
    }

    soft *= calibrationRadius / meanRadius;
    hardIronBias = bias;
    softIronMatrix = soft;

    enforceRadialEqualization = true;

    return 1;
  }

};

}
