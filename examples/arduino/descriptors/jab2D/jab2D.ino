// Puara Gestures - Jab2D example
// Turns short pushes of an object that slides on a table into four commands
// (left, right, forward, back) with the puara_gestures::Jab2D descriptor.
//
// Jab2D runs one Jab on X and one Jab on Y (the Jab example explains how a jab
// is detected and lists its outputs). For both axes together:
//   - `triggered()` is true on the update where an axis starts a jab
//   - `strongest()` names that axis (0 for X, 1 for Y, -1 for none)
//   - `magnitude()` combines the two axes into one value
//   - `current_value()` returns the signed value of each axis
//
// A push that is not aligned with an axis moves both of them. The two Jabs may
// then start on different updates, so this sketch ignores the second one for
// a short time.
//
// This sketch simulates an accelerometer (in g) that lies flat, with gravity on
// Z, and one push every second: right, left, forward, back, then a diagonal
// push that is stronger to the right. In a real project, replace readAccel()
// with the X and Y readings of your IMU.
//
// Open the Arduino Serial Monitor to see the name of each push and its
// strength.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::Jab2D jab;

const unsigned long pauseMs = 200;  // one command per push
unsigned long lastCommand = 0;

// A short push: half a sine wave of the given amplitude, lasting 80 ms.
double push(float t, float start, double amplitude) {
  float u = (t - start) / 0.08;
  return (u >= 0 && u < 1) ? amplitude * sin(PI * u) : 0.0;
}

// Simulated accelerometer, in g. The pattern repeats every 5 seconds.
puara_gestures::Coord2D readAccel(float t) {
  float p = fmod(t, 5.0);
  puara_gestures::Coord2D accel;
  accel.x = push(p, 0.5, 2.0) + push(p, 1.5, -2.0) + push(p, 4.5, 2.5);
  accel.y = push(p, 2.5, 2.0) + push(p, 3.5, -2.0) + push(p, 4.5, 1.5);
  return accel;
}

const char* commandName(int axis) {
  if (axis == 0) {
    return jab.x.direction > 0 ? "right" : "left";
  }
  return jab.y.direction > 0 ? "forward" : "back";
}

void setup() {
  Serial.begin(115200);

  // Range that starts a jab, in the unit of the data (g here), on both axes.
  jab.threshold(1.0);
}

void loop() {
  jab.update(readAccel(millis() / 1000.0));

  if (jab.triggered() && millis() - lastCommand > pauseMs) {
    lastCommand = millis();
    Serial.print(commandName(jab.strongest()));
    Serial.print(" ");
    Serial.println(jab.magnitude());
  }

  delay(10);  // about 100 Hz
}
