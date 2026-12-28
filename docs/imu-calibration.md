# Calibration of an IMU

The orientation descriptors and the orientation filters need an accelerometer, a gyroscope, and a magnetometer that agree with each other. A new sensor rarely does. Its axes can have another order or another sign, magnets and steel in the instrument change the magnetic field, and each sensor has an offset. `utils::ImuCalibration` finds these errors from one movement and corrects them, for any IMU with an accelerometer.

It needs [Eigen](https://eigen.tuxfamily.org) (the `ArduinoEigen` library in the Arduino IDE).

## Calibrate an instrument

The example [`imuCalibration`](../examples/arduino/utils/imuCalibration/imuCalibration.ino) does the whole calibration without a computer program other than a serial monitor. Write the function `readImu()` for your sensor, and follow the instructions:

1. Turn the instrument slowly in every direction for 30 seconds, upside down included. Stay away from metal furniture and speakers. Half a turn takes 3 seconds or more.
2. Lay the instrument in its level pose, and leave it still.
3. Raise its front by about 30 degrees.

The first step finds everything about the sensors. The two others tell how the chip is mounted, so the readings come back in the axes of the instrument: X to the front, Y to the left, and Z up. The example then saves the calibration in the flash memory of the ESP32.

A calibration stays valid as long as the instrument does not change. Do the three steps again after moving a magnet, a battery, or a steel part inside it. When only the chip has moved, `startMounting()` does the last two steps alone. The offset of the gyroscope changes with the temperature, and `utils::GyroCalibration` can measure it again at each start.

## In your own program

`utils::ImuCalibrationGuide` leads the performer through the steps, with a button for example:

```cpp
#include <puara/utils/calibration.h>

using Step = puara_gestures::utils::ImuCalibrationGuide::Step;
puara_gestures::utils::ImuCalibrationGuide guide; // a global variable

// when the performer presses the button:
if(guide.step == Step::idle || guide.step == Step::done)
  guide.start();
else
  guide.confirm();

// on every reading, with the time since the previous one:
if(guide.update(readImu(), seconds))
{
  print(guide.advice());      // what went wrong, or nothing
  print(guide.instruction()); // what to do now
}
if(guide.calibration.calibrated)
{
  puara_gestures::Imu9Axis imu = guide.calibration.apply(readImu());
  filter.update(imu); // the gyroscope is now in radians per second
}
```

`progress()` goes from 0 to 1 in each step, for a light or a bar.

To write another interface, use `utils::ImuCalibration` alone. It has `add()` for each reading, `fit()` to compute the calibration, and `mount()` to change the axes.

### Save the calibration

`save()` returns the whole calibration as 37 numbers, and `restore()` takes them back. `restore()` returns false for an empty memory.

```cpp
const auto values = guide.calibration.save();
flash.putBytes("calibration", values.data(), sizeof(values));
```

### Memory

Declare the calibration or the guide as a global variable. It takes about 8 kB, and `fit()` needs another 4 kB of stack. An ESP32 sketch has 8 kB of stack, so a calibration declared inside `loop()` restarts the board.

## Check the result

After a success, compare `inclination` to the inclination of the magnetic field in your city (about 70 degrees in Montreal, see the [calculator of NOAA](https://www.ngdc.noaa.gov/geomag/calculators/magcalc.shtml)). A difference of more than 5 degrees or so means that metal near the instrument has changed the field. South of the magnetic equator, set `southernHemisphere` to true before the calibration.

When `fit()` returns false, these members of `ImuCalibration` tell why. The guide translates them into `problem`.

| Large value | Cause |
|---|---|
| `accl.error` | the movement was too fast |
| `magn.error` or `error` | metal nearby disturbed the readings |
| `gyro.error` | the gyroscope reached the limit of its range, or the time given to `add()` is wrong |
| an `uncertainty` | some directions are missing |

## What the readings cannot show

- **The range of the sensor.** An accelerometer that stops at 2 g cuts a jab, and no calibration can repair it. Set the range in the driver (16 g and 2000 degrees per second suit most gestures), and check it with a fast movement.
- **The time.** An error of 1 % in the time between two readings gives an error of 1 % in the gyroscope. Measure this time on the microcontroller.
- **Two conventions.** The accelerometer has to be positive on the axis that points up, and the gyroscope has to count counterclockwise turns as positive (seen from the tip of the axis).
- **A mirror.** The accelerometer and the gyroscope have to be both right-handed or both left-handed, which is the case when they are in the same chip. If a turn to the left moves the heading to the right after a calibration, a driver has changed the sign of the axes of one of them only.

## Without one of the sensors

A sensor that only reads (0, 0, 0) is missing, and the calibration does the rest.

- Without a magnetometer, the gyroscope is compared with gravity. The heading starts anywhere and drifts slowly. The accelerometer also feels the movement of the hand, so the class keeps the scale of the gyroscope from the factory when its unit is degrees or radians per second.
- Without a gyroscope, the accelerometer and the magnetometer give the heading of a device that moves slowly. The class cannot see left-handed axes in this case.

## Precision

We tested the guide on simulated IMUs only, with random axes and mounts, offsets of about 0.05 g and 2 degrees per second, scale errors of about 2 %, and a sensor 15 cm from the wrist. The table gives the median of 200 calibrations, and the value that 95 % of them stay below.

| | Median | 95 % |
|---|---|---|
| Scale of the gyroscope | 0.4 % | 0.7 % |
| Offset of the gyroscope | 0.01 deg/s | 0.02 deg/s |
| Largest error of the tilt, over 200 poses | 2.9 degrees | 6.5 degrees |

The tilt depends the most on the speed of the movement, because the accelerometer feels the hand as well as gravity. At 120 degrees per second, the guide refuses 6 calibrations out of 10, and the error of the tilt is almost twice as large in the others.

## The field near the performer

A speaker or a steel structure near the performer turns the heading, and a calibration cannot correct it. `disturbed()` detects it, and an orientation filter can then follow the gyroscope until the field is right again:

```cpp
if(calibration.disturbed(imu.magn, filter.quaternion))
  imu.magn = {};
filter.update(imu);
```
