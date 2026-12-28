/**
 * @file calibration.h
 * @brief Wrapper header for the calibrations of an IMU.
 *
 * @details
 * It includes these calibrations, which need Eigen.
 * @li @ref puara_gestures::utils::ImuCalibration corrects the three sensors of an
 *     IMU, whatever their axes and their units are. It tells when the readings
 *     are not good enough.
 * @li @ref puara_gestures::utils::ImuCalibrationGuide leads a performer through
 *     this calibration.
 * @li @ref puara_gestures::utils::EllipsoidCalibration corrects a magnetometer or
 *     an accelerometer alone.
 * @li @ref puara_gestures::utils::GyroAlignment corrects a gyroscope from the
 *     readings of another sensor.
 * @li @ref puara_gestures::utils::Embedded_Magnetometer_Calibration scales each
 *     axis of the magnetometer from its smallest and largest value. It is the
 *     lightest one.
 */
#pragma once
#include <puara/utils/includeEigen.h>

#if defined(PUARA_HAS_EIGEN)
  #include <puara/utils/ellipsoidCalibration.h>
  #include <puara/utils/imuCalibration.h>
  #include <puara/utils/imuCalibrationGuide.h>
  #include <puara/utils/magnetometerCalibration_MinMaxScaling.h>
#endif
