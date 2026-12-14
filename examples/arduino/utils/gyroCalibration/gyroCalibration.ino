// Puara Gestures - GyroCalibration example
//
// A MEMS gyroscope reports a small rate even when it does not move (its
// bias). Orientation filters integrate the rate, so the bias becomes a drift
// that grows every second. GyroCalibration averages readings taken while the
// device is still and subtracts that average from every later reading.
//
// Workflow
//  1. Keep the device still at startup. update() collects 200 readings.
//  2. If the device moved during those readings (a standard deviation above
//     1 deg/s on any axis), the attempt is rejected and a new one starts.
//  3. Once calibrated, apply() removes the bias from each reading.
//
// This sketch simulates a gyroscope with a bias of (0.8, -1.5, 0.3) deg/s
// and a little noise, and bumps it during the first attempt. Replace
// readGyro() with your IMU driver.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// 200 readings per attempt, at most 1 deg/s of standard deviation per axis.
puara_gestures::utils::GyroCalibration gyroCal(200, 1.0);

unsigned long sampleIndex = 0;
bool bumped = false;

puara_gestures::Coord3D readGyro() {
  double noise = 0.1 * sin(sampleIndex * 0.7);
  double y = -1.5 - noise;
  // A 40 deg/s bump on y for 10 readings of the first attempt.
  if (!bumped && sampleIndex >= 50 && sampleIndex < 60) {
    y += 40.0;
  }
  ++sampleIndex;
  return {0.8 + noise, y, 0.3 + noise};
}

void printCoord(const char* label, const puara_gestures::Coord3D& c) {
  Serial.print(label);
  Serial.print(c.x, 3);
  Serial.print(", ");
  Serial.print(c.y, 3);
  Serial.print(", ");
  Serial.println(c.z, 3);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Keep the device still...");

  while (!gyroCal.calibrated) {
    gyroCal.update(readGyro());
    if (gyroCal.rejected) {
      Serial.print("Attempt rejected (std dev on y: ");
      Serial.print(gyroCal.stdDev.y, 2);
      Serial.println(" deg/s). Starting again.");
      bumped = true;
    }
    delay(5);  // about 200 Hz
  }

  printCoord("Bias (deg/s): ", gyroCal.bias);
  printCoord("Std dev (deg/s): ", gyroCal.stdDev);
}

void loop() {
  puara_gestures::Coord3D raw = readGyro();
  printCoord("raw: ", raw);
  printCoord("corrected: ", gyroCal.apply(raw));
  delay(500);
}
