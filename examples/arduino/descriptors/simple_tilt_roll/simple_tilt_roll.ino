// Puara Gestures - Simple tilt and roll example
// Computes tilt and roll from accelerometer data only, with
// puara_gestures::Tilt_Roll. It needs no gyroscope or magnetometer and runs
// a few trigonometric operations per update, so it suits small boards and
// IMUs without a magnetometer.
//
// Both outputs are in radians:
//   - roll : rotation about the X axis, atan2(z, y). It reads 0 when the
//            Y axis points up and PI/2 when the Z axis points up.
//   - tilt : angle of the X axis above the horizontal, in [-PI/2, PI/2].
//
// The result assumes gravity is the only acceleration. During fast movements
// it is less precise than the fusion filters used by Tilt and Roll.
//
// current_value() returns roll, tilt and magnitude together. The magnitude is
// the length of the acceleration vector divided by 256 (the scale of a sensor
// that reports 256 counts per G).
//
// Two usage patterns are available:
//   - Tied mode   : the detector reads from an external Coord3D automatically
//   - Direct mode : call update(x, y, z) with your readings each loop
//
// Open the Arduino Serial Plotter to see roll and tilt as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// --- Tied mode ---
puara_gestures::Coord3D accel;
puara_gestures::Tilt_Roll tiltRoll{&accel};

// --- Direct mode (alternative, no tied variable) ---
// puara_gestures::Tilt_Roll tiltRoll;
// Then loop() passes the readings with tiltRoll.update(x, y, z).

// Placeholder: replace with your accelerometer reads (any unit, as long as
// the three axes share it).
// Here the device lies flat, rocks 45 degrees each way about X, and slowly
// tips its X axis up and down by 30 degrees.
void readAccelerometer(puara_gestures::Coord3D& a) {
  const double t = millis() / 1000.0;
  const double roll = HALF_PI + (PI / 4.0) * sin(0.7 * t);
  const double tilt = (PI / 6.0) * sin(0.4 * t);
  a.x = sin(tilt);              // e.g. sensor.getAccelX()
  a.y = cos(tilt) * cos(roll);  // e.g. sensor.getAccelY()
  a.z = cos(tilt) * sin(roll);  // e.g. sensor.getAccelZ()
}

void setup() {
  Serial.begin(115200);

  // Initialize your accelerometer here
  // e.g. IMU.begin();

  Serial.println("roll,tilt");
}

void loop() {
  readAccelerometer(accel);
  tiltRoll.update();  // reads from accel automatically (tied mode)

  // --- Direct mode equivalent ---
  // tiltRoll.update(accel.x, accel.y, accel.z);

  Serial.print(tiltRoll.current_roll_value());  Serial.print(",");
  Serial.println(tiltRoll.current_tilt_value());

  delay(10);  // ~100 Hz update rate
}
