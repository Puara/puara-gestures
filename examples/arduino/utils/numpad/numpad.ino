// Puara Gestures - Numpad example
// Turns the position of a stick into a direction of the numeric keypad
// (8 is up, 6 is right, 5 is neutral) and prints it when it changes.
//
// This sketch simulates a stick that turns once every 4 seconds and rests in
// the centre for one second. In a real project, replace x and y with the
// position of your stick, from -1 to 1.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::utils::Numpad stick;

void setup() {
  Serial.begin(115200);
  stick.deadzone = 0.5;        // closer to the centre is neutral
  stick.hysteresisDeg = 10.0;  // margin against flicker between directions
  stick.invertY = false;       // here a positive y means up
}

void loop() {
  double t = fmod(millis() / 1000.0, 5.0);
  double radius = t < 4.0 ? 1.0 : 0.0;
  double x = radius * cos(t * TWO_PI / 4.0);
  double y = radius * sin(t * TWO_PI / 4.0);

  stick.update(x, y);
  if (stick.changed) {
    Serial.println(stick.value);
  }

  delay(10);
}
