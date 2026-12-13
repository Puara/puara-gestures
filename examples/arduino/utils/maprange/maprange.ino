// Puara Gestures - MapRange example
// Remaps a value from one numeric range to another.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

void setup() {
  Serial.begin(115200);

  puara_gestures::utils::MapRange mapper;
  mapper.inMin  = 0;
  mapper.inMax  = 1023;
  mapper.outMin = 0.0;
  mapper.outMax = 1.0;

  // Pass a double to get a double back. range(int) returns an int,
  // truncated toward 0, so it would print only 0 or 1 here.
  int raw[] = {0, 256, 512, 768, 1023};
  Serial.println("MapRange (ADC 0-1023 -> 0.0-1.0):");
  for (int r : raw) {
    Serial.print("  ");
    Serial.print(r);
    Serial.print(" -> ");
    Serial.println(mapper.range(static_cast<double>(r)), 4);
  }

  // Inverted output range
  mapper.outMin = 1.0;
  mapper.outMax = 0.0;
  Serial.println("MapRange (ADC 0-1023 -> 1.0-0.0, inverted):");
  for (int r : raw) {
    Serial.print("  ");
    Serial.print(r);
    Serial.print(" -> ");
    Serial.println(mapper.range(static_cast<double>(r)), 4);
  }

  // MapRangeImpl<T> stores the ranges and computes in T. In int, the division
  // truncates, so the result is rounded toward outMin (512 gives 127.6 -> 127).
  // On a board with a 16-bit int (AVR), 1023 * 255 overflows: use long there.
  puara_gestures::utils::MapRangeImpl<int> toPwm;
  toPwm.inMin  = 0;
  toPwm.inMax  = 1023;
  toPwm.outMin = 0;
  toPwm.outMax = 255;
  Serial.println("MapRangeImpl<int> (ADC 0-1023 -> PWM 0-255):");
  for (int r : raw) {
    Serial.print("  ");
    Serial.print(r);
    Serial.print(" -> ");
    Serial.println(toPwm.range(r));
  }
}

void loop() {}
