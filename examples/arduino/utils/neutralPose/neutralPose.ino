// Puara Gestures - NeutralPose example
//
// A sensor is rarely mounted flat in an instrument, with its X axis to the
// front. NeutralPose learns how it is mounted from two poses of the
// instrument, and corrects the readings.
//
// Workflow
//  1. Lay the instrument flat and call setLevel() with the accelerometer.
//  2. Raise the front of the instrument by about 30 degrees, and call
//     setFront(). It returns false when the front is not raised enough.
//  3. Copy the result into the descriptors. They then give the angles of the
//     instrument.
//
// When the X axis of the sensor already points to the front, one pose is
// enough: call tare() of the descriptor while the instrument is level.
//
// This sketch simulates a sensor that stands upright and is turned to a side.
// Replace readAccel() with your IMU driver, and wait for a button before each
// pose.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::utils::NeutralPose mounting;
puara_gestures::Tilt_Roll uncorrected;
puara_gestures::Tilt_Roll corrected;

// Placeholder: the accelerometer of an instrument whose front is raised by
// `degrees`, in G's. The Y axis of the sensor points up, and its Z axis to the
// front of the instrument.
puara_gestures::Coord3D readAccel(double degrees) {
  return {0.0, cos(degrees * DEG_TO_RAD), sin(degrees * DEG_TO_RAD)};
}

void setup() {
  Serial.begin(115200);

  mounting.setLevel(readAccel(0.0));
  if (mounting.setFront(readAccel(30.0))) {
    corrected.neutral = mounting;
  } else {
    Serial.println("Raise the front of the instrument more, and try again.");
  }

  Serial.println("front,tilt_uncorrected,tilt_corrected");
}

void loop() {
  // The front of the instrument goes up and down, 60 degrees each way.
  const double front = 60.0 * sin(0.8 * millis() / 1000.0);
  const puara_gestures::Coord3D accel = readAccel(front);

  uncorrected.update(accel);
  corrected.update(accel);

  Serial.print(front);
  Serial.print(",");
  Serial.print(uncorrected.current_tilt_value() * RAD_TO_DEG);
  Serial.print(",");
  Serial.println(corrected.current_tilt_value() * RAD_TO_DEG);

  delay(20);
}
