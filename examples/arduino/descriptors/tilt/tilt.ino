// Puara Gestures - Tilt example
// Estimates tilt (the elevation of the X axis) with puara_gestures::Tilt,
// which runs a sensor fusion filter on accelerometer and gyroscope readings.
//
// tilt() returns radians in [-PI/2, PI/2]. It reads 0 when the X axis is
// horizontal and PI/2 when it points up.
//
// Tilt also averages its output with smooth(value), over the last 50 values
// (set another count in the constructor).
//
// Sensor units (the same as the Roll example):
//   - Accelerometer : G's            (1 G = 9.81 m/s2, flat device = ~1 G on Z)
//   - Gyroscope     : degrees/second, positive for counterclockwise turns
//                     seen from the tip of the axis
//
// Open the Arduino Serial Plotter to see the outputs as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

puara_gestures::Tilt tilt;
puara_gestures::Imu6Axis imu;

unsigned long lastTime = 0;

// Placeholder: replace with your IMU reads.
// Here the device lies flat and rocks about its Y axis, 60 degrees each way.
void readImu(puara_gestures::Imu6Axis& data) {
  const double t = millis() / 1000.0;
  const double angle = (PI / 3.0) * sin(0.8 * t);        // turn about Y, radians
  const double rate  = (PI / 3.0) * 0.8 * cos(0.8 * t);  // radians/second

  data.accl.x = -sin(angle);  // e.g. sensor.getAccelX(), in G's
  data.accl.y = 0.0;
  data.accl.z = cos(angle);

  data.gyro.x = 0.0;
  data.gyro.y = rate * RAD_TO_DEG;  // e.g. sensor.getGyroY(), in degrees/second
  data.gyro.z = 0.0;
}

void setup() {
  Serial.begin(115200);

  // Initialize your IMU sensor here
  // e.g. IMU.begin();

  lastTime = millis();
  Serial.println("tilt,tilt_smooth");
}

void loop() {
  unsigned long now = millis();
  double period_sec = (now - lastTime) / 1000.0;  // time since the last update (seconds)
  lastTime = now;

  readImu(imu);

  double tiltValue = tilt.tilt(imu.accl, imu.gyro, period_sec);

  Serial.print(tiltValue);               Serial.print(",");
  Serial.println(tilt.smooth(tiltValue));

  delay(10);  // ~100 Hz update rate
}
