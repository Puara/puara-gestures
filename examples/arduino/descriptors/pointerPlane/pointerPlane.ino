// Puara Gestures - PointerPlane example
// Moves a cursor on a flat screen by pointing at it, with the
// puara_gestures::Pointer and puara_gestures::PointerPlane descriptors.
//
// Pointer turns the orientation of the device into a direction in the room
// (x to the right, y to the front, z up). PointerPlane finds where that
// direction meets a rectangle:
//   - `hit` is true when the direction meets the plane of the screen in front
//     of the user
//   - `inside` is true when that point is on the screen
//   - `position` is the point across the screen, from -1 to 1 (x to the right,
//     y up), and goes past these limits outside
//
// This sketch simulates a device that draws a figure eight a little wider than
// the screen, so the cursor stops at the border on each side. In a real
// project, replace readOrientation() with the quaternion of your fusion
// filter, and calibrate the direction as in the Pointer example.
//
// Open the Arduino Serial Plotter to see the cursor in pixels.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

const int screenPixelsX = 1920;
const int screenPixelsY = 1080;

puara_gestures::Pointer pointer;
puara_gestures::PointerPlane screen;

// Simulated orientation: a quaternion that rotates device coordinates into
// room coordinates. The device turns up by `elevation`, then to the right by
// `azimuth`.
puara_gestures::Quaternion readOrientation(float t) {
  double azimuth = 26.0 * sin(TWO_PI * t / 8.0) * DEG_TO_RAD;
  double elevation = 9.0 * sin(TWO_PI * t / 4.0) * DEG_TO_RAD;
  double ca = cos(azimuth / 2), sa = sin(azimuth / 2);
  double ce = cos(elevation / 2), se = sin(elevation / 2);
  return {ca * ce, ca * se, -sa * se, -sa * ce};
}

// Position from -1 to 1 into pixels, stopped at the border.
int toPixel(double position, int size) {
  return constrain(int((position + 1.0) * 0.5 * size), 0, size - 1);
}

void setup() {
  Serial.begin(115200);

  pointer.axis = {0.0, 1.0, 0.0};  // the device axis that points

  // A screen of 1.6 m by 0.9 m, 2 m in front of the user. The positions are in
  // the room, relative to the user (see `eye`).
  screen.center = {0.0, 2.0, 0.0};
  screen.width = 1.6;
  screen.height = 0.9;

  Serial.println("cursor_x,cursor_y,inside");
}

void loop() {
  pointer.update(readOrientation(millis() / 1000.0), 0.02);

  if (screen.update(pointer.direction)) {
    // Pixels count from the top left corner, so y is reversed.
    Serial.print(toPixel(screen.position.x, screenPixelsX));   Serial.print(",");
    Serial.print(toPixel(-screen.position.y, screenPixelsY));  Serial.print(",");
    Serial.println(screen.inside ? 100 : 0);
  }

  delay(20);  // about 50 Hz
}
