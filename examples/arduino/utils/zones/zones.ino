// Puara Gestures - Zones example
// Divides the range of a sensor into four zones and prints the zone when it
// changes. A slider can choose a preset this way, for example.
//
// The signal has to go past the edge of a zone by a margin (hysteresisRatio),
// so noise at an edge does not switch between two zones.
//
// This sketch simulates a noisy slider that goes up and down in 8 seconds. In a
// real project, replace readSlider() with your sensor.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::utils::Zones presets(0.0, 1.0, 4);

double readSlider() {
  const double noise = random(-100, 101) * 0.0002;
  return 0.5 - 0.5 * cos(millis() / 1000.0 * TWO_PI / 8.0) + noise;
}

void setup() {
  Serial.begin(115200);
  presets.hysteresisRatio = 0.2;  // a fifth of a zone
}

void loop() {
  presets.update(readSlider());
  if (presets.changed) {
    Serial.print("preset ");
    Serial.println(presets.value);  // 0 to 3
  }

  delay(10);
}
