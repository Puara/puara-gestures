// Puara Gestures - MahonyQuaternionFilter example
// Shows how to fuse accelerometer, gyroscope, and magnetometer data
// into orientation using the Mahony AHRS algorithm.
//
// Demonstrates the two main output formats:
//   - getEulerDegrees() : roll / pitch / yaw in degrees (intuitive for most use cases)
//   - getQuaternion()   : raw quaternion (w, x, y, z) for 3D engines and further math
//
// In a real project, replace the simulated sensor values below with
// readings from your actual IMU sensor.
//
// Open the Arduino Serial Plotter to see all values as live curves.

#include <Arduino.h>
#include <boost-embedded-190.h>
#include <puara-gestures.h>

// Create the filter with proportional gain Kp = 1.0 and integral gain Ki = 0.0.
// Kp controls how fast accelerometer/magnetometer feedback corrects orientation.
// Ki accumulates slow gyroscope bias corrections over time (0.0 = disabled).
puara_gestures::MahonyQuaternionFilter filter{1.0, 0.0};
puara_gestures::Imu9Axis imu;

void setup() {
  Serial.begin(115200);
  Serial.println("roll,pitch,yaw,qw,qx,qy,qz");  // CSV header for Serial Plotter
}

void loop() {
  // Simulate a device that lies flat and rocks about its X axis, 35 degrees
  // each way. Replace these lines with your real IMU sensor readings.
  const double t = millis() / 1000.0;           // elapsed time in seconds
  const double angle = 0.6 * sin(t);            // radians
  imu.gyro = {0.6 * cos(t), 0.0, 0.0};          // angular velocity (rad/s)
  imu.accl = {0.0, 9.81 * sin(angle), 9.81 * cos(angle)};  // accelerometer (m/s2)
  imu.magn = {0.3, -0.5 * sin(angle), -0.5 * cos(angle)};  // magnetometer (Gauss)

  if (filter.update(imu, false)) {
    // Euler angles: intuitive roll/pitch/yaw in degrees
    double roll, pitch, yaw;
    filter.getEulerDegrees(roll, pitch, yaw);

    // Raw quaternion: use this for 3D math, game engines, or further processing
    auto q = filter.getQuaternion();

    Serial.print(roll);    Serial.print(",");
    Serial.print(pitch);   Serial.print(",");
    Serial.print(yaw);     Serial.print(",");
    Serial.print(q.w, 4);  Serial.print(",");
    Serial.print(q.x, 4);  Serial.print(",");
    Serial.print(q.y, 4);  Serial.print(",");
    Serial.println(q.z, 4);
  }

  delay(50);  // ~20 Hz update rate
}
