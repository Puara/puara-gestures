// Puara Gestures - Spin3D example
// Follows the rotation of an object about three axes, such as a ball or a
// staff that spins, with the puara_gestures::Spin3D descriptor.
//
// Spin3D runs one Spin on each axis of a gyroscope (spin.x, spin.y and spin.z).
// The Spin example lists their outputs (velocity, angle, revolutions, turns
// and direction). For the three axes together:
//   - `magnitude()` is the rotation speed, whatever the axis
//   - `current_value()` returns the velocity of each axis
//
// This sketch simulates a gyroscope (in degrees per second). The object makes
// two turns about X, then two turns back, then one turn about Z, then it rolls
// about the three axes. In a real project, replace readGyro() with the
// readings of your IMU.
//
// Open the Arduino Serial Plotter to see the speed and the turns of each axis.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// Tied mode: update() reads this variable.
puara_gestures::Coord3D gyro;
puara_gestures::Spin3D spin{&gyro};

// Simulated gyroscope, in degrees per second. The pattern lasts 8 seconds.
puara_gestures::Coord3D readGyro(float t) {
  float p = fmod(t, 8.0);
  if (p < 2) {
    return {360.0, 0.0, 0.5};  // two turns about X, with some noise on Z
  }
  if (p < 4) {
    return {-360.0, 0.0, 0.5};  // two turns back
  }
  if (p < 6) {
    return {0.0, 0.0, 180.0};  // one turn about Z
  }
  return {90.0, 90.0, 90.0};  // a roll about the diagonal
}

void setup() {
  Serial.begin(115200);

  spin.set_revolution(360.0);  // input units in a full turn (360 for degrees)
  spin.set_deadzone(1.0);      // rates of 1 degree per second or less read as 0

  Serial.println("speed,revolutions_x,revolutions_y,revolutions_z");
}

void loop() {
  gyro = readGyro(millis() / 1000.0);
  spin.update();  // reads gyro, and times itself

  // Each axis also has `turns`, the number of whole turns. For instance,
  // spin.z.turns can choose a step in a sequence.
  Serial.print(spin.magnitude() / 360.0);  Serial.print(",");  // turns per second
  Serial.print(spin.x.revolutions);        Serial.print(",");
  Serial.print(spin.y.revolutions);        Serial.print(",");
  Serial.println(spin.z.revolutions);

  delay(10);  // about 100 Hz
}
