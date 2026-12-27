// Puara Gestures - Combo example with a group and values
// Recognizes gestures on a touch strip (or a slider) with the
// puara_gestures::Combo descriptor.
//
// Wire a touch strip or a potentiometer to the analog pin below, and a button
// between the other pin and GND. Zones divides the strip into four zones, and
// the group "zone" of Combo has one symbol for each of them (zone0 to zone3):
//   - zone0 > zone1 > zone2 > zone3    a slide from one end to the other
//   - zone3 > zone0 > zone3            two jumps between the ends
//   - zone1&A                          the button, while the finger is in zone 1
//
// Each input can carry a value, which value() returns for each step when the
// command fires. This sketch gives the position on the strip to the button, so
// the third command knows where in the zone the finger was.
//
// Open the Arduino Serial Monitor, then play the commands.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// Change these pins to match your board.
constexpr int PIN_STRIP = 4;
constexpr int PIN_BUTTON = 21;

puara_gestures::Combo combo;
puara_gestures::utils::Zones strip(0.0, 4095.0, 4);  // range of analogRead()
int zone;
int button;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  zone = combo.group("zone", 4);
  button = combo.symbol("A");

  // A finger is slower than a stick.
  combo.gapMs = 500;
  combo.windowMs = 1500;
  combo.add("slide", "zone0 > zone1 > zone2 > zone3");
  combo.add("jumps", "zone3 > zone0 > zone3");
  combo.add("accent", "zone1&A");
}

void loop() {
  const double position = analogRead(PIN_STRIP);
  strip.update(position);
  combo.set(zone, strip.value);

  if (digitalRead(PIN_BUTTON) == LOW) {
    combo.press(button, combo.now(), position);
  } else {
    combo.release(button);
  }

  combo.update();
  if (combo.trigger) {
    Serial.print(combo.name());
    Serial.print(" speed ");
    Serial.print(combo.speed);
    Serial.print(" value ");
    Serial.println(combo.value(0));
  }

  delay(5);
}
