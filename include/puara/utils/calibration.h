/**
 * @file calibration.h
 * @brief Wrapper header for the calibrations of the magnetometer and the
 * accelerometer.
 *
 * @details
 * It includes three calibrations, which need Eigen.
 * @li @ref puara_gestures::utils::ImuCalibration corrects both sensors and the
 *     turn between their axes, for a precise heading. It tells when the readings
 *     are not good enough.
 * @li @ref puara_gestures::utils::EllipsoidCalibration does the same for one
 *     sensor.
 * @li @ref puara_gestures::utils::Embedded_Magnetometer_Calibration scales each
 *     axis of the magnetometer from its smallest and largest value. It is the
 *     lightest one.
 */
#pragma once
#include <puara/utils/includeEigen.h>

#if defined(PUARA_HAS_EIGEN)
  #include <puara/utils/ellipsoidCalibration.h>
  #include <puara/utils/imuCalibration.h>
  #include <puara/utils/magnetometerCalibration_MinMaxScaling.h>
#endif
