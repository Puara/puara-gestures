// Puara Gestures - ImuCalibration example
//
// This sketch calibrates any IMU, and keeps the result after a restart. You only
// have to write readImu(). The order, the signs, and the units of the axes do
// not matter, because the calibration finds them.
//
// Workflow
//  1. Open the Serial Monitor (115200 baud), away from metal furniture and
//     speakers. Send any letter to start.
//  2. Turn the instrument slowly in every direction for 30 seconds, upside down
//     included.
//  3. Lay it level, leave it still, and send a letter.
//  4. Raise its front by about 30 degrees, and send a letter.
//
// From then on, apply() returns readings in the axes of the instrument (X to the
// front, Y to the left, and Z up), and disturbed() tells when a magnet comes
// near. The filter then follows the gyroscope.
//
// After a success, check the inclination (the angle at which the magnetic field
// points down). It is about 70 degrees in Montreal. A calculator such as
// https://www.ngdc.noaa.gov/geomag/calculators/magcalc.shtml gives the value of
// your city. In the southern hemisphere, set southernHemisphere to true in
// setup().
//
// This class needs the ArduinoEigen library. The calibration example of this
// folder shows a lighter method for the magnetometer, which is less accurate.

#include <Arduino.h>
#include <ArduinoEigen.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

#ifdef ESP32
#include <Preferences.h>
#endif

using namespace puara_gestures;
using Step = utils::ImuCalibrationGuide::Step;

// It has to stay a global variable, because it is too large for the stack.
utils::ImuCalibrationGuide guide;
MahonyQuaternionFilter filter;

// Replace the content of this function with your IMU driver, for example:
//
//   sensor.read();
//   return {{sensor.ax, sensor.ay, sensor.az},   // accelerometer
//           {sensor.gx, sensor.gy, sensor.gz},   // gyroscope
//           {sensor.mx, sensor.my, sensor.mz}};  // magnetometer, or {}
//
// This placeholder simulates a performer who follows the instructions. The X axis
// of its accelerometer and of its gyroscope is reversed, as in the LSM9DS1.
Imu9Axis readImu() {
  static Quaternion pose;
  static unsigned long last = 0;
  const unsigned long now = millis();
  const double seconds = (now - last) / 1000.0;
  last = now;

  Coord3D rate;  // radians per second
  if (guide.step == Step::turning) {
    const double t = now / 1000.0;
    rate = {sin(0.9 * t), cos(0.7 * t), sin(0.4 * t + 1.0)};
    pose = rotation_math::integrate(pose, rate, seconds);
  } else if (guide.step == Step::front) {
    pose = rotation_math::axisAngle({0.0, 1.0, 0.0}, -0.5);
  } else {
    pose = {};
  }

  const Quaternion toDevice = rotation_math::conjugate(pose);
  const Coord3D up = rotation_math::rotate(toDevice, {0.0, 0.0, 1.0});
  // 0.5 gauss, pointing to the north and down by 70 degrees.
  const Coord3D field = rotation_math::rotate(toDevice, {0.171, 0.0, -0.470});
  const double noise = random(-100, 101) * 0.00005;
  return {{-up.x + 0.03 + noise, up.y - 0.02 - noise, up.z + 0.04 + noise},
          {-57.3 * rate.x + 1.5, 57.3 * rate.y - 0.8, 57.3 * rate.z + 0.3},
          {1.15 * field.x + 0.08 * field.y + 0.30 + noise,
           0.08 * field.x + 0.90 * field.y - 0.20 + noise,
           1.05 * field.z + 0.10 - noise}};
}

void saveCalibration() {
#ifdef ESP32
  const auto values = guide.calibration.save();
  Preferences flash;
  flash.begin("imu");
  flash.putBytes("calibration", values.data(), sizeof(values));
  flash.end();
#endif
}

bool loadCalibration() {
#ifdef ESP32
  utils::ImuCalibration::Values values{};
  Preferences flash;
  flash.begin("imu");
  flash.getBytes("calibration", values.data(), sizeof(values));
  flash.end();
  return guide.calibration.restore(values);
#else
  return false;
#endif
}

void setup() {
  Serial.begin(115200);
  // guide.calibration.southernHemisphere = true;
  if (loadCalibration()) {
    Serial.println("The saved calibration is in use. Send a letter to replace it.");
  } else {
    Serial.println(guide.instruction());
  }
}

void loop() {
  static unsigned long lastReading = micros();
  const Imu9Axis raw = readImu();
  const unsigned long now = micros();
  const double seconds = (now - lastReading) * 1e-6;
  lastReading = now;

  if (Serial.available() && isalpha(Serial.read())) {
    if (guide.step == Step::idle || guide.step == Step::done) {
      guide.start();
      Serial.println(guide.instruction());
    } else {
      guide.confirm();
    }
  }

  if (guide.update(raw, seconds)) {
    Serial.println(guide.advice());
    Serial.println(guide.instruction());
    if (guide.step == Step::done) {
      Serial.print("Inclination: ");
      Serial.println(guide.calibration.inclination, 1);
      saveCalibration();
      filter.reset();
    }
  }

  static unsigned long lastPrint = 0;
  const bool print = millis() - lastPrint > 500;
  if (print) {
    lastPrint = millis();
  }

  if (guide.step == Step::turning) {
    if (print) {
      Serial.print("Progress: ");
      Serial.println(guide.progress(), 2);
    }
  } else if (guide.calibration.calibrated) {
    Imu9Axis imu = guide.calibration.apply(raw);
    const bool disturbed = guide.calibration.disturbed(imu.magn, filter.quaternion);
    if (disturbed) {
      imu.magn = {};
    }
    filter.startOrUpdate(imu, seconds);

    if (print) {
      double roll, pitch, yaw;
      filter.getEulerDegrees(roll, pitch, yaw);
      Serial.print(disturbed ? "disturbed" : "clear");
      Serial.print(" roll=");
      Serial.print(roll, 1);
      Serial.print(" pitch=");
      Serial.print(pitch, 1);
      Serial.print(" yaw=");
      Serial.println(yaw, 1);
    }
  }

  delay(10);  // about 100 readings per second
}
