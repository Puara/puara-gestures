// Puara Gestures - Pointer example
// Turns a device orientation into a pointing direction with the
// puara_gestures::Pointer descriptor, calibrates it with two buttons, and finds
// where it lands on a dome with puara_gestures::PointerSphere.
//
// The orientation is a quaternion that rotates device coordinates into room
// coordinates (x to the right, y to the front, z up), for example from a
// fusion filter running without the magnetometer. Its heading starts anywhere
// and drifts, so two buttons calibrate it in use:
//   - CENTER says "I point at the front now" (center)
//   - ALIGN freezes the cursor while held, the user points at it, and the
//     release aligns the device onto it (beginAlign / endAlign)
//
// Open the Arduino Serial Plotter to see the azimuth, the elevation and the
// cursor position on the domemaster image.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

const int centerPin = 0;  // replace with your button pins (to ground)
const int alignPin = 1;

puara_gestures::Pointer pointer;
puara_gestures::PointerSphere dome;

unsigned long lastMicros = 0;
bool centerWasDown = false;
bool alignWasDown = false;

// Placeholder: replace with your fusion filter's output.
puara_gestures::Quaternion readOrientation() { return {1.0, 0.0, 0.0, 0.0}; }

void setup() {
  Serial.begin(115200);
  pinMode(centerPin, INPUT_PULLUP);
  pinMode(alignPin, INPUT_PULLUP);

  pointer.axis = {1.0, 0.0, 0.0};  // the device axis that points
  pointer.smoothing = 0.05;        // seconds

  dome.radius = 9.0;               // metres
  dome.eye = {0.0, 0.0, 0.0};      // the user's seat, relative to the dome centre
  dome.fov = 180.0;                // aperture of the domemaster image

  Serial.println("azimuth,elevation,x,y");
  lastMicros = micros();
}

void loop() {
  unsigned long now = micros();
  double dt = (now - lastMicros) * 1e-6;
  lastMicros = now;

  pointer.update(readOrientation(), dt);

  bool centerDown = digitalRead(centerPin) == LOW;
  if (centerDown && !centerWasDown) {
    pointer.center(0.0);
  }
  centerWasDown = centerDown;

  bool alignDown = digitalRead(alignPin) == LOW;
  if (alignDown && !alignWasDown) {
    pointer.beginAlign();
  }
  if (!alignDown && alignWasDown) {
    pointer.endAlign();
  }
  alignWasDown = alignDown;

  dome.update(pointer.direction);

  Serial.print(pointer.azimuth);    Serial.print(",");
  Serial.print(pointer.elevation);  Serial.print(",");
  Serial.print(dome.fisheye.x);     Serial.print(",");
  Serial.println(dome.fisheye.y);

  delay(10);  // ~100 Hz
}
