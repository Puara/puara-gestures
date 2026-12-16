// Puara Gestures - Jab example
// Shows how to detect jabs (short, sharp swings) in accelerometer data with
// Jab (one axis) and Jab3D (three axes).
//
// Jab watches the range of the last samples on one axis (their maximum minus
// their minimum, over 10 updates by default). When that range rises above
// `threshold`, a jab starts:
//   - `trigger` is true for that update only
//   - `direction` is +1 for a swing up and -1 for a swing down
//   - `intensity` holds the largest range reached during the jab
//   - `count` goes up by one
// `current_value()` returns the range signed by the direction while the jab
// lasts, then 0.
//
// Jab3D runs one Jab on each axis (jab3d.x, jab3d.y and jab3d.z).
// `triggered()` tells when any axis starts a jab, `strongest()` names the
// axis that jabbed hardest, and `magnitude()` combines the three axes into
// one value.
//
// This sketch simulates an accelerometer (in g) at rest with gravity on Z,
// and a jab every second: along X, along Y (down, then up on the next
// round), then diagonal along X and Z. In a real project, replace
// readAccel() with readings from your IMU.
//
// Open the Arduino Serial Plotter to see the jab values of each axis, the
// magnitude, and the direction of the last jab on Y.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// --- Jab3D (tied mode) ---
// Reads accel automatically on each update().
puara_gestures::Coord3D accel;
puara_gestures::Jab3D jab3d{&accel};

// --- Jab (direct mode) ---
// Watches the Y axis alone. The value is passed to update() on each loop.
puara_gestures::Jab jabY;

// A short swing: half a sine wave of the given amplitude, lasting 80 ms.
double swing(float t, float start, double amplitude) {
  float u = (t - start) / 0.08;
  return (u >= 0 && u < 1) ? amplitude * sin(PI * u) : 0.0;
}

// Simulated accelerometer, in g. The pattern repeats every 3 seconds.
void readAccel(float t) {
  float p = fmod(t, 3.0);
  bool oddRound = (long)(t / 3.0) % 2;
  accel.x = swing(p, 0.5, 3.0) + swing(p, 2.5, 2.5);
  accel.y = swing(p, 1.5, oddRound ? 3.0 : -3.0);
  accel.z = 1.0 + swing(p, 2.5, 2.5);  // gravity, then the diagonal jab
}

void setup() {
  Serial.begin(115200);

  // A jab starts when the range of the window rises above the threshold,
  // in the unit of the data (g here). Jab exposes it as a member, and
  // Jab3D as a method that sets the three axes at once.
  jab3d.threshold(2.0);
  jabY.threshold = 2.0;

  // Optional settings, shown with their default values:
  jab3d.window(10);      // updates in the window
  jab3d.minInterval(0);  // ms to wait after a jab before the next one

  Serial.println("jab_x,jab_y,jab_z,magnitude,last_y_direction");
}

void loop() {
  readAccel(millis() / 1000.0);

  jab3d.update();        // tied mode: reads accel
  jabY.update(accel.y);  // direct mode

  if (jab3d.triggered()) {
    // A jab started on this update. jab3d.strongest() gives its axis
    // (0 for X, 1 for Y, 2 for Z), and that axis describes the jab,
    // for instance jab3d.y.direction and jab3d.y.intensity.
  }

  puara_gestures::Coord3D values = jab3d.current_value();
  Serial.print(values.x);           Serial.print(",");
  Serial.print(values.y);           Serial.print(",");
  Serial.print(values.z);           Serial.print(",");
  Serial.print(jab3d.magnitude());  Serial.print(",");
  Serial.println(jabY.direction);

  delay(10);  // about 100 Hz
}
