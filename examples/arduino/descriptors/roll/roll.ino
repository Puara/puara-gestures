// Puara Gestures - Roll example
// Estimates roll (rotation about the X axis) from 9DoF IMU data with
// puara_gestures::Roll, which runs a sensor fusion filter on accelerometer,
// gyroscope and magnetometer readings.
//
// roll() returns radians in [-PI, PI]. It reads 0 when the Y axis points up
// and PI/2 when the Z axis points up (device lying flat).
//
// Roll also offers three helpers for the output:
//   - smooth(value) : average over the last 50 values (set another count in the constructor)
//   - wrap(value)   : fold the value into [0, 2*PI] (set another range in the constructor)
//   - unwrap(value) : remove the jump at +-PI so a full turn keeps counting
//
// Sensor units (the same as the Tilt example):
//   - Accelerometer : G's            (1 G = 9.81 m/s2, flat device = ~1 G on Z)
//   - Gyroscope     : degrees/second
//   - Magnetometer  : Gauss
//
// Open the Arduino Serial Plotter to see the outputs as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::Roll roll;
puara_gestures::Imu9Axis imu;

unsigned long lastTime = 0;

// Placeholder: replace with your IMU reads.
// Here the device lies flat and rocks about its X axis, 60 degrees each way.
void readImu(puara_gestures::Imu9Axis& data) {
  const double t = millis() / 1000.0;
  const double angle = HALF_PI + (PI / 3.0) * sin(0.8 * t);  // radians
  const double rate  = (PI / 3.0) * 0.8 * cos(0.8 * t);      // radians/second

  data.accl.x = 0.0;
  data.accl.y = cos(angle);  // e.g. sensor.getAccelY(), in G's
  data.accl.z = sin(angle);

  data.gyro.x = rate * RAD_TO_DEG;  // e.g. sensor.getGyroX(), in degrees/second
  data.gyro.y = 0.0;
  data.gyro.z = 0.0;

  data.magn.x = 0.25;               // e.g. sensor.getMagX(), in Gauss
  data.magn.y = -0.4 * cos(angle);
  data.magn.z = -0.4 * sin(angle);
}

void setup() {
  Serial.begin(115200);

  // Initialize your IMU sensor here
  // e.g. IMU.begin();

  lastTime = millis();
  Serial.println("roll,roll_smooth,roll_wrapped");
}

void loop() {
  unsigned long now = millis();
  double period_sec = (now - lastTime) / 1000.0;  // time since the last update (seconds)
  lastTime = now;

  readImu(imu);

  double rollValue = roll.roll(imu.accl, imu.gyro, imu.magn, period_sec);

  Serial.print(rollValue);               Serial.print(",");
  Serial.print(roll.smooth(rollValue));  Serial.print(",");
  Serial.println(roll.wrap(rollValue));

  delay(10);  // ~100 Hz update rate
}
