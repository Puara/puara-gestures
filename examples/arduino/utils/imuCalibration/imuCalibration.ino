// Puara Gestures - ImuCalibration example
//
// A heading needs a precise magnetometer and a precise accelerometer. Magnets
// and steel parts in the instrument change the readings of the first one, the
// second one has an offset, and the axes of the two sensors never match exactly.
// ImuCalibration corrects these errors from one movement, and refuses to answer
// when the readings are not good enough.
//
// Workflow
//  1. Send 'c' over Serial, and turn the instrument slowly in every direction,
//     away from metal furniture and speakers.
//  2. The sketch listens for 30 seconds, then tries fit() twice per second and
//     stops when it succeeds.
//  3. From then on, apply() corrects each reading, and disturbed() tells when a
//     magnet comes near. The filter then follows the gyroscope.
//
// After a success, check the inclination (the angle at which the magnetic field
// points down). It is about 70 degrees in Montreal. A calculator such as
// https://www.ngdc.noaa.gov/geomag/calculators/magcalc.shtml gives the value of
// your city.
//
// This class needs the ArduinoEigen library. The calibration example of this
// folder shows a lighter method for the magnetometer, which is less accurate.
//
// This sketch simulates the readings. Replace readImu() with your IMU driver.

#include <Arduino.h>
#include <ArduinoEigen.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

using namespace puara_gestures;

utils::ImuCalibration calibration;
MahonyQuaternionFilter filter;

bool calibrating = false;
unsigned long startTime = 0;
unsigned long lastFit = 0;
unsigned long lastPrint = 0;

// Placeholder: a device that turns about X, while X itself turns about the
// vertical. The magnetometer has a hard iron and a soft iron error, and its axes
// are turned by 3 degrees. The accelerometer has an offset.
Imu9Axis readImu() {
  static Quaternion pose;
  const double seconds = 0.02;
  const double t = millis() / 1000.0;
  const Coord3D rate{1.0, 0.6 * sin(0.2 * t), 0.6 * cos(0.3 * t)};  // radians per second
  pose = rotation_math::integrate(pose, rate, seconds);

  const Quaternion toDevice = rotation_math::conjugate(pose);
  const Coord3D up = rotation_math::rotate(toDevice, {0.0, 0.0, 1.0});
  // 0.5 gauss, pointing to the north and down by 70 degrees.
  Coord3D field = rotation_math::rotate(toDevice, {0.171, 0.0, -0.470});
  field = rotation_math::rotate(rotation_math::axisAngle({0.0, 0.0, 1.0}, 0.052), field);
  const double noise = random(-100, 101) * 0.00005;
  return {{up.x + 0.03 + noise, up.y - 0.02 - noise, up.z + 0.04 + noise},
          rate,
          {1.15 * field.x + 0.08 * field.y + 0.30 + noise,
           0.08 * field.x + 0.90 * field.y - 0.20 + noise,
           1.05 * field.z + 0.10 - noise}};
}

void printQuality(const char* name, double error, double uncertainty) {
  Serial.print(name);
  Serial.print(" error=");
  Serial.print(error, 3);
  Serial.print(" uncertainty=");
  Serial.println(uncertainty, 3);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Send 'c' to start the calibration.");
}

void loop() {
  const unsigned long now = millis();
  const Imu9Axis raw = readImu();

  if (Serial.available() && Serial.read() == 'c') {
    calibration.clear();
    calibrating = true;
    startTime = lastFit = now;
    Serial.println("Turn the instrument slowly in every direction...");
  }

  if (calibrating) {
    calibration.add(raw);
    if (now - startTime > 30000 && now - lastFit > 500) {
      lastFit = now;
      const bool good = calibration.fit();
      if (good) {
        Serial.print("Calibrated. Inclination: ");
        Serial.println(calibration.inclination, 1);
        filter.startFrom(calibration.apply(raw));
      } else if (now - startTime > 60000) {
        Serial.println("Not good enough. Send 'c' to try again.");
      }
      calibrating = !good && now - startTime <= 60000;
      printQuality("accelerometer", calibration.accl.error, calibration.accl.uncertainty);
      printQuality("magnetometer ", calibration.magn.error, calibration.magn.uncertainty);
      printQuality("both         ", calibration.error, calibration.uncertainty);
    }
  } else if (calibration.calibrated) {
    Imu9Axis imu = calibration.apply(raw);
    const bool disturbed = calibration.disturbed(imu.magn, filter.quaternion);
    if (disturbed) {
      imu.magn = {};
    }
    filter.update(imu);

    if (now - lastPrint > 500) {
      lastPrint = now;
      double roll, pitch, yaw;
      filter.getEulerDegrees(roll, pitch, yaw);
      Serial.print(disturbed ? "disturbed" : "clear");
      Serial.print(" yaw=");
      Serial.println(yaw, 1);
    }
  }

  delay(20);  // about 50 readings per second
}
