/**
* @file imu_motion.h
* @brief Perfect IMU readings of a simulated motion, and recorded ones.
* @see https://github.com/Puara/puara-gestures
*/
#pragma once

#include "test_helpers.h"

#include <puara/structs.h>
#include <puara/utils/rotation.h>

#include <cmath>
#include <vector>

struct ImuSample
{
  puara_gestures::Coord3D accl; // g
  puara_gestures::Coord3D gyro; // degrees per second
  double period = 0.0;          // seconds since the previous sample
  puara_gestures::Coord3D up;   // real direction of up, in device coordinates
};

// Readings at 100 Hz of a device that follows `pose`, a function of the time
// in seconds that returns the rotation from device to room coordinates.
template <typename Pose>
std::vector<ImuSample> simulateImu(Pose pose, double duration)
{
  using namespace puara_gestures;
  using namespace puara_gestures::rotation_math;
  const double period = 0.01;
  std::vector<ImuSample> samples;
  Quaternion previous = pose(0.0);
  for(double t = 0.0; t <= duration; t += period)
  {
    const Quaternion now = pose(t);
    const Quaternion step = multiply(conjugate(previous), now);
    previous = now;

    ImuSample s;
    s.period = period;
    s.up = rotate(conjugate(now), {0.0, 0.0, 1.0});
    s.accl = s.up;
    // The step is small, so twice its vector part is the turn in radians.
    s.gyro = scale({step.x, step.y, step.z}, 2.0 / period / deg);
    samples.push_back(s);
  }
  return samples;
}

// An arm movement: 60 degrees each way about X and 40 about Y, while turning.
inline puara_gestures::Quaternion waving(double t)
{
  using namespace puara_gestures::rotation_math;
  const auto turn = axisAngle({0.0, 0.0, 1.0}, 0.8 * std::sin(0.7 * t));
  const auto pitch = axisAngle({0.0, 1.0, 0.0}, 0.7 * std::sin(1.9 * t));
  const auto roll = axisAngle({1.0, 0.0, 0.0}, 1.0 * std::sin(2.6 * t));
  return multiply(turn, multiply(pitch, roll));
}

// Recorded readings. The accelerometer and the gyroscope of that IMU used
// left-handed axes, so the X axis is turned around to get right-handed ones.
inline std::vector<ImuSample> recordedImu(std::string_view filename)
{
  const rapidcsv::Document doc(
      getTestDataPath(filename).string(), rapidcsv::LabelParams(0, -1));
  std::vector<ImuSample> samples;
  for(size_t row = 0; row < doc.GetRowCount(); ++row)
  {
    ImuSample s;
    s.period = readCsvDouble(doc, "timestamp", row);
    s.accl = {-readCsvDouble(doc, "accl_x", row), readCsvDouble(doc, "accl_y", row),
              readCsvDouble(doc, "accl_z", row)};
    s.gyro = {-readCsvDouble(doc, "gyro_x", row), readCsvDouble(doc, "gyro_y", row),
              readCsvDouble(doc, "gyro_z", row)};
    s.up = puara_gestures::rotation_math::normalize(s.accl);
    samples.push_back(s);
  }
  return samples;
}
