// Puara Gestures - Combo example
// Shows how to recognize sequences of inputs, such as the motions of a
// fighting game, with the puara_gestures::Combo descriptor.
//
// Wire five buttons between the pins below and GND: four for the directions
// and one for the action (A). Numpad turns the four directions into the digits
// of a numeric keypad (2 is down, 6 is right, 3 is down-right, 5 is neutral),
// and Combo compares the inputs with the registered commands:
//   - 623A     right, down, down-right, then A
//   - 236A     down, down-right, right, then A
//   - [4]6A    left held for 0.8 s, then right and A
//   - 66       right twice
//
// When a command is completed:
//   - `trigger` is true for that update only
//   - `index` and `name()` tell which command it was
//   - `speed` goes from 0 (slow) to 1 (fast)
// `progress` rises from 0 to 1 while a command is being played.
//
// Open the Arduino Serial Monitor, then play the commands.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// Change these pins to match your board.
constexpr int PIN_UP = 4;
constexpr int PIN_DOWN = 5;
constexpr int PIN_LEFT = 18;
constexpr int PIN_RIGHT = 19;
constexpr int PIN_ACTION = 21;

puara_gestures::Combo combo;
puara_gestures::utils::Numpad pad;
int action;

// The buttons connect the pin to GND, so LOW means pressed.
bool pressed(int pin) { return digitalRead(pin) == LOW; }

void addCommand(const char* name, const char* sequence) {
  int result = combo.add(name, sequence);
  if (result < 0) {
    Serial.print("Error ");
    Serial.print(result);
    Serial.print(" in the command ");
    Serial.println(name);
  }
}

void setup() {
  Serial.begin(115200);
  for (int pin : {PIN_UP, PIN_DOWN, PIN_LEFT, PIN_RIGHT, PIN_ACTION}) {
    pinMode(pin, INPUT_PULLUP);
  }

  action = combo.symbol("A");

  // The first command registered wins when two are completed by the same input.
  addCommand("shoryuken", "623A");
  addCommand("hadouken", "236A");
  addCommand("sonicboom", "[4]6A");
  addCommand("dash", "66");
}

void loop() {
  pad.update(pressed(PIN_UP), pressed(PIN_DOWN), pressed(PIN_LEFT), pressed(PIN_RIGHT));
  if (pad.changed) {
    combo.direction(pad.value);
  }

  if (pressed(PIN_ACTION)) {
    combo.press(action);
  } else {
    combo.release(action);
  }

  combo.update();
  if (combo.trigger) {
    Serial.print(combo.name());
    Serial.print(" speed ");
    Serial.println(combo.speed);
  }

  delay(5);  // also hides the bounce of the buttons
}
