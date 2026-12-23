/**
* @file gestures.h
* @brief Sensor fusion and gestural descriptors algorithms.
* @see https://github.com/Puara/puara-gestures
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
*/

#pragma once

#include <IMU_Sensor_Fusion/imu_orientation.h>
#include <puara/descriptors/breath.h>
#include <puara/descriptors/button.h>
#include <puara/descriptors/combo.h>
#include <puara/descriptors/envelope.h>
#include <puara/descriptors/impact.h>
#include <puara/descriptors/heading.h>
#include <puara/descriptors/derivative.h>
#include <puara/descriptors/freefall.h>
#include <puara/descriptors/jab.h>
#include <puara/descriptors/rhythm.h>
#include <puara/descriptors/multitouch.h>
#include <puara/descriptors/ribbon.h>
#include <puara/descriptors/pointer.h>
#include <puara/descriptors/roll.h>
#include <puara/descriptors/segmenter.h>
#include <puara/descriptors/shake.h>
#include <puara/descriptors/simple_tilt_roll.h>
#include <puara/descriptors/spin.h>
#include <puara/descriptors/stillness.h>
#include <puara/descriptors/sweep.h>
#include <puara/descriptors/tilt.h>
#include <puara/descriptors/touchArrayGestureDetector.h>
#include <puara/utils.h>