// Puara Gestures - Sweep example
// Shows how to detect a large and quick change of a continuous signal, such
// as an arm that rises or drops, with the puara_gestures::Sweep descriptor.
//
// Sweep compares each reading with the lowest and the highest readings of the
// last `windowMs` milliseconds. When the change goes above `threshold`:
//   - `trigger` is true for that update only
//   - `direction` is +1 for a sweep up and -1 for a sweep down
//   - `intensity` holds the largest change reached during the sweep
//   - `count` goes up by one
// `current_value()` returns the change signed by the direction while the
// sweep lasts, then 0.
//
// This sketch simulates the elevation of an arm, in degrees. The arm rises
// quickly, drops quickly, then rises and drops slowly. Only the quick
// movements trigger. In a real project, replace readElevation() with the
// elevation given by your IMU.
//
// Open the Arduino Serial Plotter to see the elevation, the signed change,
// and the direction of each trigger.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// Reports both directions.
puara_gestures::Sweep sweep;

// Reports drops only, one every 1.5 seconds at most.
puara_gestures::Sweep dropOnly;

// Straight line from a to b between the times start and end.
double line(double t, double start, double end, double a, double b) {
  if (t <= start) return a;
  if (t >= end) return b;
  return a + (b - a) * (t - start) / (end - start);
}

// Simulated elevation, in degrees. The pattern repeats every 8 seconds.
double readElevation(double t) {
  double p = fmod(t, 8.0);
  if (p < 2.0) return line(p, 0.5, 0.8, 0.0, 90.0);  // quick raise
  if (p < 4.0) return line(p, 2.0, 2.3, 90.0, 0.0);  // quick drop
  if (p < 6.0) return line(p, 4.0, 6.0, 0.0, 90.0);  // slow raise
  return line(p, 6.0, 8.0, 90.0, 0.0);               // slow drop
}

void setup() {
  Serial.begin(115200);

  sweep.threshold = 54.0;  // degrees, the unit of the data
  sweep.windowMs = 600;    // ms the change may take

  dropOnly = sweep;
  dropOnly.smoothMs = 120;      // low-pass filter for a noisy sensor
  dropOnly.minInterval = 1500;  // ms to wait after a drop before the next one
  dropOnly.watch = puara_gestures::Sweep::Down;

  Serial.println("elevation,sweep,trigger,drops");
}

void loop() {
  double elevation = readElevation(millis() / 1000.0);

  sweep.update(elevation);
  dropOnly.update(elevation);

  if (dropOnly.trigger) {
    // The arm dropped by dropOnly.intensity degrees so far.
  }

  Serial.print(elevation);              Serial.print(",");
  Serial.print(sweep.current_value());  Serial.print(",");
  Serial.print(sweep.trigger ? 50 * sweep.direction : 0);  Serial.print(",");
  Serial.println(dropOnly.count);

  delay(10);  // about 100 Hz
}
