// Puara Gestures - Shake example
// Turns acceleration into a smooth "shake energy" that grows while the device
// is shaken and decays once it calms down, using puara_gestures::Shake (one
// axis) and puara_gestures::Shake3D (three axes). Shake2D works the same way
// for two axes.
//
// Each axis compares the size of its reading with `threshold`:
//   - above it, the energy grows, and `fast_leak` sets how quickly it follows
//   - below it, the energy decays at `slow_leak` and snaps to 0 once small
//
// Feed it acceleration with gravity removed (linear acceleration), or another
// signal that rests near 0. Raw accelerometer data always reads about 1 G on
// the axis that points up, so that axis would always count as shaking.
//
// Two usage patterns are shown:
//   - Tied mode   : the detector reads from an external variable automatically
//   - Direct mode : pass the values to update() explicitly each loop
//
// Open the Arduino Serial Plotter to see the shake energy as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// --- Shake (tied mode) ---
// Watches the X axis. The detector reads from accel_x automatically each update().
double accel_x = 0.0;
puara_gestures::Shake shake{&accel_x};

// --- Shake3D (direct mode) ---
// Watches all three axes. Values are passed to update() each loop.
puara_gestures::Shake3D shake3d;

// Placeholder: replace with your IMU's linear acceleration, in G's.
// Here the device is shaken along X for 3 seconds, then rests for 3 seconds,
// and moves gently along Y the whole time.
puara_gestures::Coord3D readLinearAcceleration() {
  const double t = millis() / 1000.0;
  const bool shaking = fmod(t, 6.0) < 3.0;
  puara_gestures::Coord3D a;
  a.x = shaking ? 1.5 * sin(TWO_PI * 5.0 * t) : 0.0;  // 5 Hz shake
  a.y = 0.3 * sin(TWO_PI * 0.5 * t);                  // slow sway
  a.z = 0.0;
  return a;
}

void setup() {
  Serial.begin(115200);

  // Readings smaller than this (in absolute value) count as no shaking.
  shake.threshold = 0.1;
  shake3d.threshold(0.1);  // sets x, y and z together

  // Optional: how fast the energy follows a shake, and how fast it decays.
  shake.fast_leak = 0.6;
  shake.slow_leak = 0.3;

  Serial.println("shake_x,shake3d_x,shake3d_y,shake3d_z");
}

void loop() {
  puara_gestures::Coord3D accel = readLinearAcceleration();

  accel_x = accel.x;
  shake.update();          // tied mode: reads accel_x
  shake3d.update(accel);   // direct mode: values passed explicitly

  puara_gestures::Coord3D energy3d = shake3d.current_value();

  Serial.print(shake.current_value());  Serial.print(",");
  Serial.print(energy3d.x);             Serial.print(",");
  Serial.print(energy3d.y);             Serial.print(",");
  Serial.println(energy3d.z);

  delay(10);  // ~100 Hz update rate
}
