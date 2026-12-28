/*
  PlatformIO Embedded Verification Test for puara-gestures

  This test runner converts a small, portable subset of the existing
  Catch2 host tests into an embedded-friendly serial output harness.
*/

#include <Arduino.h>
#include <algorithm>
#include <cmath>

#include <puara/gestures.h>

static int g_failures = 0;
static int g_checks = 0;

static void logResult(bool pass, const char* testName) {
  g_checks += 1;
  if (!pass) {
    g_failures += 1;
    Serial.print("FAIL: ");
    Serial.println(testName);
  } else {
    Serial.print("PASS: ");
    Serial.println(testName);
  }
}

static bool almostEqual(double a, double b, double tol = 1e-6) {
  return std::fabs(a - b) <= tol;
}

static void testEigen() {
  const char* name = "Eigen identity matrix";
  Eigen::Matrix3f mat = Eigen::Matrix3f::Identity();
  logResult(mat(0, 0) == 1.0f && mat(1, 1) == 1.0f && mat(2, 2) == 1.0f, name);
}

static void testArrayAverage() {
  const char* name = "utils::arrayAverage and arrayAverageWithoutZero";
  const int data[] = {1, 2, 3, 4, 5};
  const double avg1 = puara_gestures::utils::arrayAverage(data, 0, 5);
  const double avg2 = puara_gestures::utils::arrayAverage(data, 1, 4);

  double data2[] = {1.0, 0.0, 3.0, 0.0, 5.0};
  const double avgNoZero = puara_gestures::utils::arrayAverageWithoutZero(data2, 5);

  logResult(almostEqual(avg1, 3.0) && almostEqual(avg2, 3.0) && almostEqual(avgNoZero, 3.0), name);
}

static void testBitShiftArrayL() {
  const char* name = "utils::bitShiftArrayL";
  int orig[] = {1, 1, 0, 0};
  int shifted[4] = {0};
  int shifted2[4] = {0};

  puara_gestures::utils::bitShiftArrayL(orig, shifted, 4, 1);
  puara_gestures::utils::bitShiftArrayL(orig, shifted2, 4, 2);

  bool ok = (shifted[0] == ((orig[0] << 1) | (orig[1] >> 7))) &&
            (shifted[1] == ((orig[1] << 1) | (orig[2] >> 7))) &&
            (shifted[2] == ((orig[2] << 1) | (orig[3] >> 7))) &&
            (shifted[3] == (orig[3] << 1)) &&
            (shifted2[0] == ((shifted[0] << 1) | (shifted[1] >> 7))) &&
            (shifted2[1] == ((shifted[1] << 1) | (shifted[2] >> 7))) &&
            (shifted2[2] == ((shifted[2] << 1) | (shifted[3] >> 7))) &&
            (shifted2[3] == (shifted[3] << 1));

  logResult(ok, name);
}

static void testBlobDetector() {
  const char* name = "BlobDetector core behavior";
  puara_gestures::BlobDetector<4> detector;
  int data[] = {0, 1, 1, 1, 0};

  detector.detect1D(data, 5);
  bool ok = detector.blobCount == 1 && detector.blobStartPos[0] == 1 && detector.blobSize[0] == 3;
  logResult(ok, name);
}

static void testStructAliases() {
  const char* name = "Spherical struct aliases";
  puara_gestures::Spherical s{};
  s.azimuth = 1.1;
  s.elevation = 2.2;
  s.distance = 3.3;
  bool ok = almostEqual(s.yaw, 1.1) && almostEqual(s.pitch, 2.2) && almostEqual(s.r, 3.3);
  s.yaw = -0.5;
  s.pitch = -1.25;
  s.r = 9.75;
  ok &= almostEqual(s.azimuth, -0.5) && almostEqual(s.elevation, -1.25) && almostEqual(s.distance, 9.75);
  logResult(ok, name);
}

static void testBoostCircularBuffer() {
  const char* name = "boost::circular_buffer basic";
  boost::circular_buffer<int> buf(4);
  buf.push_back(1);
  buf.push_back(2);
  buf.push_back(3);
  bool ok = (buf.size() == 3 && buf[0] == 1 && buf[2] == 3);
  logResult(ok, name);
}

static void testCircularBuffer() {
  const char* name = "CircularBuffer fixed capacity";
  puara_gestures::utils::CircularBuffer buf;
  buf.size = 3;
  buf.add(1.0);
  buf.add(2.0);
  buf.add(3.0);
  buf.add(4.0);

  bool ok = (buf.buffer.size() == 3 && buf.buffer[0] == 4.0 && buf.buffer[1] == 3.0 && buf.buffer[2] == 2.0);
  logResult(ok, name);
}

static void testMapRange() {
  const char* name = "MapRange mapping behavior";
  puara_gestures::utils::MapRange mapper;
  mapper.inMin = 0;
  mapper.inMax = 10;
  mapper.outMin = 0;
  mapper.outMax = 100;

  bool ok = (mapper.range(5) == 50.0) && (mapper.range(0) == 0.0) && (mapper.range(10) == 100.0);
  mapper.outMin = 2;
  mapper.outMax = 2;
  ok &= (mapper.range(5) == 2.0);
  logResult(ok, name);
}

static void testThreshold() {
  const char* name = "Threshold clamp behavior";
  puara_gestures::utils::Threshold threshold(-2.0, 2.0);

  bool ok = (threshold.update(1.5) == 1.5) && (threshold.current == 1.5);
  ok &= (threshold.update(3.0) == 2.0) && (threshold.current == 3.0);
  ok &= (threshold.update(-4.0) == -2.0) && (threshold.current == -4.0);
  ok &= (threshold.update(0.0) == 0.0) && (threshold.current == 0.0);

  logResult(ok, name);
}

static void testSmooth() {
  const char* name = "Smooth rolling average";
  puara_gestures::utils::Smooth smoother(3.0);

  bool ok = almostEqual(smoother.smooth(1.0), 1.0);
  ok &= almostEqual(smoother.smooth(2.0), 1.5);
  ok &= almostEqual(smoother.smooth(4.0), (1.0 + 2.0 + 4.0) / 3.0);
  ok &= almostEqual(smoother.smooth(5.0), (2.0 + 4.0 + 5.0) / 3.0);

  smoother.clear();
  ok &= smoother.list.empty();
  ok &= almostEqual(smoother.smooth(10.0), 10.0);

  logResult(ok, name);
}

// Rocks a device about one axis, 40 degrees each way, and returns the largest
// difference between `measure(accel, gyro, period)` and the real angle.
template <typename Measure>
static double worstRockingError(bool aboutX, Measure measure) {
  const double period = 0.01;
  double worst = 0.0;
  for (int i = 0; i < 300; ++i) {
    const double t = i * period;
    const double angle = 0.7 * std::sin(3.0 * t);
    const double rate = 0.7 * 3.0 * std::cos(3.0 * t) * RAD_TO_DEG;
    puara_gestures::Coord3D accl{0.0, 0.0, std::cos(angle)};
    puara_gestures::Coord3D gyro{0.0, 0.0, 0.0};
    (aboutX ? accl.y : accl.x) = (aboutX ? 1.0 : -1.0) * std::sin(angle);
    (aboutX ? gyro.x : gyro.y) = rate;
    const double expected = aboutX ? HALF_PI - angle : -angle;
    worst = std::max(worst, std::fabs(measure(accl, gyro, period) - expected));
  }
  return worst;
}

static void testRollDescriptor() {
  puara_gestures::Roll roll;
  const double worst = worstRockingError(true, [&](const auto& accl, const auto& gyro, double period) {
    return roll.roll(accl, gyro, period);
  });
  logResult(worst < 0.02, "Roll follows a rocking device");
}

static void testTiltDescriptor() {
  puara_gestures::Tilt tilt;
  const double worst = worstRockingError(false, [&](const auto& accl, const auto& gyro, double period) {
    return tilt.tilt(accl, gyro, period);
  });
  logResult(worst < 0.02, "Tilt follows a rocking device");
}

static void testSimpleTiltRollDescriptor() {
  const char* name = "Simple Tilt/Roll embedded sample";

  puara_gestures::Tilt_Roll simple;
  simple.update(0.0, 0.0, 1.0);
  bool ok = true;
  ok &= almostEqual(simple.current_roll_value(), M_PI_2, 1e-6);
  ok &= almostEqual(simple.current_tilt_value(), 0.0, 1e-6);

  simple.update(1.0, 0.0, 0.0);
  ok &= almostEqual(simple.current_roll_value(), 0.0, 1e-6);
  ok &= almostEqual(simple.current_tilt_value(), M_PI_2, 1e-3);

  puara_gestures::Coord3D imu_data{0.0, 0.0, 1.0};
  puara_gestures::Tilt_Roll tied(&imu_data);
  tied.update();
  ok &= almostEqual(tied.current_roll_value(), M_PI_2, 1e-6);
  ok &= almostEqual(tied.current_tilt_value(), 0.0, 1e-6);

  logResult(ok, name);
}

static void testTouchDescriptor() {
  const char* name = "Touch descriptor embedded sample";
  constexpr int maxNumBlobs = 4;
  constexpr int touchSizeEdge = 4;
  constexpr int touchSize = 16;

  puara_gestures::TouchArrayGestureDetector<maxNumBlobs, touchSizeEdge> detector;
  int touchArray[touchSize] = {0};

  touchArray[0] = 1;
  touchArray[5] = 1;
  touchArray[6] = 1;
  touchArray[8] = 1;
  touchArray[9] = 1;
  touchArray[10] = 1;
  touchArray[14] = 1;
  touchArray[15] = 1;

  detector.update(touchArray, touchSize);

  bool ok = true;
  ok &= almostEqual(detector.totalTouchAverage, 0.5, 1e-3);
  ok &= almostEqual(detector.topTouchAverage, 0.25, 1e-3);
  ok &= almostEqual(detector.middleTouchAverage, 0.625, 1e-3);
  ok &= almostEqual(detector.bottomTouchAverage, 0.5, 1e-3);
  ok &= detector.totalBrush >= 0.0f;
  ok &= detector.totalRub >= 0.0f;

  std::fill(std::begin(touchArray), std::end(touchArray), 0);
  touchArray[1] = 1;
  touchArray[6] = 1;
  touchArray[7] = 1;
  touchArray[9] = 1;
  touchArray[10] = 1;
  touchArray[11] = 1;
  touchArray[15] = 1;

  detector.update(touchArray, touchSize);
  ok &= almostEqual(detector.totalTouchAverage, 0.4375, 1e-3);
  ok &= almostEqual(detector.topTouchAverage, 0.25, 1e-3);
  ok &= almostEqual(detector.middleTouchAverage, 0.625, 1e-3);
  ok &= almostEqual(detector.bottomTouchAverage, 0.25, 1e-3);
  ok &= detector.totalBrush >= 0.0f;
  ok &= detector.totalRub >= 0.0f;

  logResult(ok, name);
}

static void testButtonDescriptor() {
  const char* name = "Button descriptor embedded sample";

  puara_gestures::Button button;
  button.countInterval = 1;
  button.holdInterval = 1000;

  button.update(1);
  delay(5);
  button.update(0);
  delay(5);
  button.update(0);

  bool ok = true;
  ok &= (button.tap == 1);
  ok &= (button.doubleTap == 0);
  ok &= (button.tripleTap == 0);
  ok &= (button.pressTime > 0);
  ok &= (button.count == 0);

  puara_gestures::Button doubleTapButton;
  doubleTapButton.countInterval = 1;
  doubleTapButton.holdInterval = 1000;

  doubleTapButton.update(1);
  delay(5);
  doubleTapButton.update(0);
  doubleTapButton.update(1);
  delay(5);
  doubleTapButton.update(0);
  delay(5);
  doubleTapButton.update(0);

  ok &= (doubleTapButton.tap == 0);
  ok &= (doubleTapButton.doubleTap == 1);
  ok &= (doubleTapButton.tripleTap == 0);

  puara_gestures::Button holdButton;
  holdButton.countInterval = 1000;
  holdButton.holdInterval = 5;

  holdButton.update(1);
  delay(10);
  holdButton.update(1);

  ok &= holdButton.hold;
  logResult(ok, name);
}

static void testJabDescriptor() {
  const char* name = "Jab descriptor embedded sample";

  puara_gestures::Jab jab;
  jab.threshold = 1.0;

  bool ok = true;
  ok &= almostEqual(jab.update(5.516652, 0), 0.0);
  ok &= almostEqual(jab.update(3.8303106, 100), -1.6863414);
  ok &= jab.trigger && jab.direction == -1 && jab.count == 1;
  ok &= almostEqual(jab.update(4.2335014, 200), -1.6863414);
  ok &= !jab.trigger;
  ok &= almostEqual(jab.update(-0.5012963, 300), -6.0179487);
  ok &= almostEqual(jab.intensity, 6.0179487);

  puara_gestures::Coord1D tiedData{0.0};
  puara_gestures::Jab tiedJab(&tiedData);
  tiedJab.threshold = 1.0;
  tiedData.x = 0.0;
  tiedJab.update();
  tiedData.x = 4.0;
  tiedJab.update();
  ok &= almostEqual(tiedJab.current_value(), 4.0);

  puara_gestures::Jab2D jab2d;
  jab2d.threshold(1.0);
  jab2d.update(puara_gestures::Coord2D{0.0, 0.0}, 0);
  jab2d.update(puara_gestures::Coord2D{3.0, -3.0}, 100);
  auto val2d = jab2d.current_value();
  ok &= almostEqual(val2d.x, 3.0);
  ok &= almostEqual(val2d.y, -3.0);

  puara_gestures::Jab3D jab3d;
  jab3d.threshold(1.0);
  jab3d.update(puara_gestures::Coord3D{0.0, 0.0, 0.0}, 0);
  jab3d.update(puara_gestures::Coord3D{3.0, -3.0, 1.5}, 100);
  auto val3d = jab3d.current_value();
  ok &= almostEqual(val3d.x, 3.0);
  ok &= almostEqual(val3d.y, -3.0);
  ok &= almostEqual(val3d.z, 1.5);
  ok &= jab3d.triggered();

  logResult(ok, name);
}

static void testSweepDescriptor() {
  const char* name = "Sweep descriptor embedded sample";

  puara_gestures::Sweep sweep;
  sweep.threshold = 50.0;
  sweep.windowMs = 500;

  bool ok = true;
  ok &= almostEqual(sweep.update(80.0, 0), 0.0);
  ok &= almostEqual(sweep.update(50.0, 100), 0.0);
  ok &= almostEqual(sweep.update(20.0, 200), -60.0);
  ok &= sweep.trigger && sweep.direction == -1 && sweep.count == 1;
  ok &= almostEqual(sweep.update(80.0, 300), 60.0);
  ok &= sweep.trigger && sweep.direction == 1 && sweep.count == 2;

  puara_gestures::Sweep filtered;
  filtered.threshold = 50.0;
  filtered.smoothMs = 100;
  filtered.update(0.0, 0);
  filtered.update(10.0, 100);
  ok &= almostEqual(filtered.smoothed, 10.0 * (1.0 - std::exp(-1.0)));

  logResult(ok, name);
}

static void testComboDescriptor() {
  const char* name = "Combo descriptor embedded sample";

  puara_gestures::Combo combo;
  const int action = combo.symbol("A");
  bool ok = true;
  ok &= combo.add("hadouken", "236A") == 0;
  ok &= combo.add("sonicboom", "[4]6A") == 1;
  ok &= combo.add("wrong", "236B") == puara_gestures::Combo::UnknownSymbol;

  combo.direction(2, 0);
  combo.direction(3, 50);
  combo.direction(6, 100);
  ok &= !combo.update(100) && almostEqual(combo.progress, 0.75);
  combo.press(action, 150);
  ok &= combo.update(150) && combo.index == 0 && almostEqual(combo.speed, 0.75);
  combo.release(action, 200);
  ok &= !combo.update(200);

  combo.direction(4, 1000);
  combo.direction(6, 1900);
  combo.press(action, 1950);
  ok &= combo.update(1950) && combo.index == 1 && combo.durationMs == 50;

  const int zone = combo.group("zone", 3);
  ok &= combo.add("slide", "zone0 > zone2&A") == 2;
  combo.release(action, 1960);
  combo.set(zone, 0, 3000);
  combo.set(zone, 2, 3060);
  ok &= !combo.update(3060);
  combo.press(action, 3180, 0.4);
  ok &= combo.update(3180) && combo.index == 2;
  ok &= almostEqual(combo.value(0), 1.0) && almostEqual(combo.value(1), 0.4);

  puara_gestures::utils::Numpad stick;
  ok &= stick.update(0.0, 1.0) == 2 && stick.changed;
  ok &= stick.update(1.0, 1.0) == 3;

  logResult(ok, name);
}

static void testShakeDescriptor() {
  const char* name = "Shake descriptor embedded sample";

  puara_gestures::Shake shake;
  shake.threshold = 0.1;
  shake.fast_leak = 0.6;
  shake.slow_leak = 0.3;
  shake.frequency(0);

  bool ok = true;
  ok &= almostEqual(shake.update(10.0), 1.0);
  ok &= almostEqual(shake.current_value(), 1.0);
  ok &= almostEqual(shake.update(0.0), 0.3);
  ok &= almostEqual(shake.update(0.0), 0.09);
  ok &= almostEqual(shake.update(0.0), 0.027);
  ok &= almostEqual(shake.update(0.0), 0.0);

  puara_gestures::Coord1D tiedData{0.0};
  puara_gestures::Shake tiedShake(&tiedData);
  tiedShake.threshold = 0.1;
  tiedShake.frequency(0);
  tiedData.x = 0.0;
  tiedShake.update();
  tiedData.x = 10.0;
  tiedShake.update();
  ok &= almostEqual(tiedShake.current_value(), 1.0);
  ok &= almostEqual(tiedData.x, 10.0);

  puara_gestures::Shake2D shake2d;
  shake2d.threshold(0.1);
  shake2d.frequency(0);
  shake2d.update(10.0, 5.0);
  auto val2d = shake2d.current_value();
  ok &= almostEqual(val2d.x, 1.0);
  ok &= almostEqual(val2d.y, 0.5);

  puara_gestures::Shake3D shake3d;
  shake3d.threshold(0.1);
  shake3d.frequency(0);
  shake3d.update(10.0, 5.0, 2.0);
  auto val3d = shake3d.current_value();
  ok &= almostEqual(val3d.x, 1.0);
  ok &= almostEqual(val3d.y, 0.5);
  ok &= almostEqual(val3d.z, 0.2);

  logResult(ok, name);
}

static void testIMUFilters() {
  const char* name = "IMU filter quaternion normalization";

  puara_gestures::Imu9Axis imu{
      {0.0, 0.0, 9.81},
      {1.0, 2.0, 3.0},
      {0.3, 0.0, 0.5}
  };

  bool ok = true;

  puara_gestures::MadgwickQuaternionFilter madgwick(0.1);
  ok &= (madgwick.update(imu, true) == false);
  delay(5);
  ok &= (madgwick.update(imu, true) == true);
  ok &= almostEqual(madgwick.getQuaternion().w * madgwick.getQuaternion().w +
                    madgwick.getQuaternion().x * madgwick.getQuaternion().x +
                    madgwick.getQuaternion().y * madgwick.getQuaternion().y +
                    madgwick.getQuaternion().z * madgwick.getQuaternion().z,
                    1.0);
  madgwick.reset();
  ok &= almostEqual(madgwick.getQuaternion().w, 1.0) &&
        almostEqual(madgwick.getQuaternion().x, 0.0) &&
        almostEqual(madgwick.getQuaternion().y, 0.0) &&
        almostEqual(madgwick.getQuaternion().z, 0.0) &&
        almostEqual(madgwick.lastUpdateMicros, 0);

  ok &= (madgwick.updateWithTimestamp(imu, 0, true) == false);
  ok &= (madgwick.updateWithTimestamp(imu, 1000, true) == false);
  ok &= (madgwick.updateWithTimestamp(imu, 1500, true) == true);
  ok &= almostEqual(madgwick.getQuaternion().w * madgwick.getQuaternion().w +
                    madgwick.getQuaternion().x * madgwick.getQuaternion().x +
                    madgwick.getQuaternion().y * madgwick.getQuaternion().y +
                    madgwick.getQuaternion().z * madgwick.getQuaternion().z,
                    1.0);


  puara_gestures::MahonyQuaternionFilter mahony(1.0, 0.0);
  ok &= (mahony.update(imu, true) == false);
  delay(5);
  ok &= (mahony.update(imu, true) == true);
  ok &= almostEqual(mahony.getQuaternion().w * mahony.getQuaternion().w +
                    mahony.getQuaternion().x * mahony.getQuaternion().x +
                    mahony.getQuaternion().y * mahony.getQuaternion().y +
                    mahony.getQuaternion().z * mahony.getQuaternion().z,
                    1.0);

  mahony.reset();
  ok &= almostEqual(mahony.getQuaternion().w, 1.0) &&
        almostEqual(mahony.getQuaternion().x, 0.0) &&
        almostEqual(mahony.getQuaternion().y, 0.0) &&
        almostEqual(mahony.getQuaternion().z, 0.0) &&
        almostEqual(mahony.lastUpdateMicros, 0);

  ok &= (mahony.updateWithTimestamp(imu, 0, true) == false);
  ok &= (mahony.updateWithTimestamp(imu, 1000, true) == false);
  ok &= (mahony.updateWithTimestamp(imu, 1500, true) == true);
  ok &= almostEqual(mahony.getQuaternion().w * mahony.getQuaternion().w +
                    mahony.getQuaternion().x * mahony.getQuaternion().x +
                    mahony.getQuaternion().y * mahony.getQuaternion().y +
                    mahony.getQuaternion().z * mahony.getQuaternion().z,
                    1.0);


  puara_gestures::KalmanQuaternionFilter kalman(0.001, 0.01);
  ok &= (kalman.update(imu, true) == false);
  delay(5);
  ok &= (kalman.update(imu, true) == true);
  ok &= almostEqual(kalman.getQuaternion().w * kalman.getQuaternion().w +
                    kalman.getQuaternion().x * kalman.getQuaternion().x +
                    kalman.getQuaternion().y * kalman.getQuaternion().y +
                    kalman.getQuaternion().z * kalman.getQuaternion().z,
                    1.0);

  kalman.reset();
  ok &= almostEqual(kalman.getQuaternion().w, 1.0) &&
        almostEqual(kalman.getQuaternion().x, 0.0) &&
        almostEqual(kalman.getQuaternion().y, 0.0) &&
        almostEqual(kalman.getQuaternion().z, 0.0) &&
        almostEqual(kalman.lastUpdateMicros, 0);

  ok &= (kalman.updateWithTimestamp(imu, 0, true) == false);
  ok &= (kalman.updateWithTimestamp(imu, 1000, true) == false);
  ok &= (kalman.updateWithTimestamp(imu, 1500, true) == true);
  ok &= almostEqual(kalman.getQuaternion().w * kalman.getQuaternion().w +
                    kalman.getQuaternion().x * kalman.getQuaternion().x +
                    kalman.getQuaternion().y * kalman.getQuaternion().y +
                    kalman.getQuaternion().z * kalman.getQuaternion().z,
                    1.0);

  logResult(ok, name);
}

static void testNeutralPose() {
  const char* name = "Neutral pose embedded sample";

  // A sensor that stands upright: its Y axis points up and its Z axis to the
  // front of the instrument.
  puara_gestures::utils::NeutralPose mounting;
  bool ok = mounting.setLevel({0.0, 1.0, 0.0});
  ok &= !mounting.setFront({0.0, 1.0, 0.0});
  ok &= mounting.setFront({0.0, std::cos(0.5), std::sin(0.5)});

  puara_gestures::Tilt_Roll tilt;
  tilt.neutral = mounting;
  tilt.update(0.0, std::cos(0.8), std::sin(0.8));
  ok &= almostEqual(tilt.current_tilt_value(), 0.8);

  tilt.tare();
  tilt.update(0.0, std::cos(0.8), std::sin(0.8));
  ok &= almostEqual(tilt.current_tilt_value(), 0.0);

  logResult(ok, name);
}

static void testEmbeddedMagnetometerCalibration() {
  const char* name = "Embedded magnetometer calibration";
  constexpr size_t sampleCount = 24;
  puara_gestures::Coord3D samples[sampleCount];

  for (size_t i = 0; i < sampleCount; ++i) {
    const double longitude = 2.0 * M_PI * static_cast<double>(i) / static_cast<double>(sampleCount);
    const double latitude = M_PI * static_cast<double>(i) / static_cast<double>(sampleCount) - M_PI / 2.0;
    double x = std::cos(latitude) * std::cos(longitude);
    double y = std::cos(latitude) * std::sin(longitude);
    double z = std::sin(latitude);

    x = x * 1.25 + 0.22;
    y = y * 0.68 - 0.16;
    z = z * 1.14 + 0.06;
    samples[i] = {x, y, z};
  }

  puara_gestures::utils::Embedded_Magnetometer_Calibration calib(sampleCount);
  bool ok = (calib.generateMagnetometerMatrices(samples, sampleCount) == 1);

  for (size_t i = 0; ok && i < sampleCount; ++i) {
    puara_gestures::Imu9Axis raw{};
    raw.magn = samples[i];
    calib.applyMagnetometerCalibration(raw);
    const double r = std::sqrt(calib.myCalIMU.magn.x * calib.myCalIMU.magn.x +
                              calib.myCalIMU.magn.y * calib.myCalIMU.magn.y +
                              calib.myCalIMU.magn.z * calib.myCalIMU.magn.z);
    ok &= almostEqual(r, 1.0, 0.25);
  }

  logResult(ok, name);
}

static void testMagnetometerEllipsoidFit() {
  const char* name = "Magnetometer ellipsoid fit";

  puara_gestures::utils::EllipsoidCalibration calibration;
  auto read = [](double t) -> puara_gestures::Coord3D {
    const double x = std::cos(t);
    const double y = std::sin(t) * std::cos(0.05 * t);
    const double z = std::sin(t) * std::sin(0.05 * t);
    return {1.2 * x + 0.1 * y + 0.3, 0.1 * x + 0.9 * y - 0.2, z + 0.1};
  };
  bool ok = !calibration.fit();
  for (int i = 0; i < 400; ++i) {
    calibration.add(read(0.2 * i));
  }
  ok &= calibration.fit();
  ok &= almostEqual(calibration.bias.x, 0.3) && almostEqual(calibration.bias.y, -0.2) &&
        almostEqual(calibration.bias.z, 0.1);
  const puara_gestures::Coord3D v = calibration.apply(read(7.0));
  ok &= almostEqual(v.x * v.x + v.y * v.y + v.z * v.z, 1.0);

  logResult(ok, name);
}

static void testImuCalibration() {
  const char* name = "IMU calibration";

  using namespace puara_gestures;
  // Static, because the calibration and fit() together need more than the 8 kB
  // of stack of an Arduino sketch.
  static utils::ImuCalibration calibration;
  // A magnetometer turned by 90 degrees about Z, with a bias, an accelerometer
  // with an offset, and a gyroscope in degrees per second. The X axis of the last
  // two is reversed.
  auto read = [](const Quaternion& pose, const Coord3D& rate) -> Imu9Axis {
    const Quaternion toDevice = rotation_math::conjugate(pose);
    const Coord3D up = rotation_math::rotate(toDevice, {0.0, 0.0, 1.0});
    const Coord3D field = rotation_math::rotate(toDevice, {0.6, 0.0, -0.8});
    return {{-up.x + 0.05, up.y, up.z - 0.04},
            {-57.29578 * rate.x + 2.0, 57.29578 * rate.y, 57.29578 * rate.z - 1.0},
            {field.y + 0.3, -field.x, field.z - 0.2}};
  };
  bool ok = !calibration.fit();
  Quaternion pose;
  auto rate = [](double i) -> Coord3D {
    return {std::sin(0.045 * i), std::cos(0.035 * i), std::sin(0.02 * i + 1.0)};
  };
  for (int i = 0; i < 600; ++i) {
    pose = rotation_math::integrate(pose, rate(i - 0.5), 0.05);
    calibration.add(read(pose, rate(i)), 0.05);
  }
  ok &= calibration.fit();
  ok &= almostEqual(calibration.inclination, 53.1301, 1e-2);
  // The calibration comes back from the flash memory after a restart.
  const auto saved = calibration.save();
  ok &= calibration.restore(saved) && !calibration.restore({});
  const Imu9Axis flat = calibration.apply(read({}, {0.5, 1.0, -2.0}));
  ok &= almostEqual(flat.accl.x, 0.0) && almostEqual(flat.accl.z, 1.0);
  ok &= almostEqual(flat.gyro.x, 0.5, 1e-2) && almostEqual(flat.gyro.y, 1.0, 1e-2) &&
        almostEqual(flat.gyro.z, -2.0, 1e-2);
  ok &= almostEqual(flat.magn.x, 0.6) && almostEqual(flat.magn.y, 0.0) &&
        almostEqual(flat.magn.z, -0.8);
  ok &= !calibration.disturbed(flat.magn, {});
  ok &= calibration.disturbed({0.6, 0.4, -0.8}, {});

  logResult(ok, name);
}

static void testRollingMinMax() {
  const char* name = "RollingMinMax sliding range";
  puara_gestures::utils::RollingMinMax<int> window(3);

  bool ok = true;
  auto result1 = window.update(5);
  ok &= (result1.min == 5 && result1.max == 5);

  auto result2 = window.update(3);
  ok &= (result2.min == 3 && result2.max == 5);

  auto result3 = window.update(8);
  ok &= (result3.min == 3 && result3.max == 8);

  auto result4 = window.update(1);
  ok &= (result4.min == 1 && result4.max == 8);

  auto result5 = window.update(9);
  ok &= (result5.min == 1 && result5.max == 9);

  logResult(ok, name);
}

static void testDiscretizer() {
  const char* name = "Discretizer change detection";
  puara_gestures::utils::Discretizer<int> detector;

  bool ok = detector.isNew(10) && (detector.getLatestValue() == 10);
  ok &= !detector.isNew(10);
  ok &= detector.isNew(20) && (detector.getLatestValue() == 20);
  ok &= !detector.isNew(20);
  ok &= detector.isNew(15) && (detector.getLatestValue() == 15);

  logResult(ok, name);
}

static void runEmbeddedTests() {
  Serial.println("=== puara-gestures embedded sanity tests ===");

  testEigen();
  testArrayAverage();
  testBitShiftArrayL();
  testBlobDetector();
  testStructAliases();
  testBoostCircularBuffer();
  testCircularBuffer();
  testMapRange();
  testThreshold();
  testSmooth();
  testRollDescriptor();
  testTiltDescriptor();
  testSimpleTiltRollDescriptor();
  testTouchDescriptor();
  testButtonDescriptor();
  testJabDescriptor();
  testSweepDescriptor();
  testComboDescriptor();
  testShakeDescriptor();
  testIMUFilters();
  testNeutralPose();
  testEmbeddedMagnetometerCalibration();
  testMagnetometerEllipsoidFit();
  testImuCalibration();
  testRollingMinMax();
  testDiscretizer();

  Serial.print("Total checks: ");
  Serial.println(g_checks);
  Serial.print("Failures: ");
  Serial.println(g_failures);

  if (g_failures == 0) {
    Serial.println("=== EMBEDDED TESTS PASSED ===");
  } else {
    Serial.println("=== EMBEDDED TESTS FAILED ===");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  runEmbeddedTests();
}

void loop() {
  delay(1000);
}
