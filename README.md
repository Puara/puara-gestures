# Puara Gestures

Puara Gestures is a C++ library that turns sensor data into gestures for digital musical instruments and interactive installations. It reads accelerometers, gyroscopes, touch sensors, buttons, and other signals, and it gives events (a jab, a tap, a dropped arm) and continuous values (a tilt angle, the energy of a shake). It is header-only and runs on microcontrollers such as the ESP32, on computers, and in [ossia score](https://ossia.io).

## Choose a descriptor

A descriptor is a class that reads one kind of signal and gives one kind of gesture.

| You want | Use | Input |
|---|---|---|
| **Movement** |  |  |
| A punch, a flick, a jab in the air | [`Jab`][ex-jab], `Jab2D`, [`Jab3D`][ex-jab3d] | acceleration of 1, 2, or 3 axes |
| A hit on a surface, a drum stroke | [`Impact`][ex-impact] | magnitude of the acceleration, piezo |
| An arm that drops or rises, a fader thrown to one end | [`Sweep`][ex-sweep] | position, angle, distance |
| Shaking | [`Shake`][ex-shake], `Shake2D`, `Shake3D` | acceleration without gravity |
| A throw or a drop | [`Freefall`][ex-freefall] | total acceleration |
| How much the performer moves | [`Envelope`][ex-envelope] | any level |
| The start and the end of a movement | [`Segmenter`][ex-segmenter] | any level |
| Holding still | [`Stillness`][ex-stillness] | any level |
| Speed, acceleration, and jerk | [`Derivative`][ex-derivative] | position |
| **Orientation** |  |  |
| Tilt and roll | [`Tilt_Roll`][ex-tilt_roll] | accelerometer |
| Tilt and roll of a device that moves fast | [`Tilt` and `Roll`][ex-tilt-and-roll] | accelerometer, gyroscope |
| Rotation speed and number of turns | [`Spin`][ex-spin], `Spin3D` | gyroscope |
| Compass heading | [`Heading`][ex-heading] | accelerometer, magnetometer |
| Pointing at a dome or a screen | [`Pointer`][ex-pointer], `PointerSphere`, `PointerPlane` | orientation of the device or of a phone |
| **Touch and buttons** |  |  |
| Taps, double taps, and holds | [`Button`][ex-button] | button or level |
| Brushing and rubbing along a strip | [`BrushRubDetector`][ex-brushrubdetector] | position on the strip |
| Brushing and rubbing on separate touch sensors | [`TouchArrayGestureDetector`][ex-toucharraygesturedetector] | array of 0 and 1 |
| Position, slides, and taps on a strip | [`Ribbon`][ex-ribbon] | position on the strip, touched or not |
| Pinch, twist, and pan | [`MultiTouch`][ex-multitouch] | two touch positions |
| **Breath and time** |  |  |
| Breath control | [`Breath`][ex-breath] | pressure |
| Tempo and beat | [`Rhythm`][ex-rhythm] | button or trigger |
| A sequence of gestures or buttons | [`Combo`][ex-combo] | triggers of other descriptors, buttons, a stick |

The names link to a short example of each class. [Sweep and Jab: choosing between them][sweep-guide] compares the two detectors of quick movements.

## Install

The library needs C++17 and [Boost](https://www.boost.org) (headers only). Eigen is optional, and only the calibration of the magnetometer and the accelerometer uses it.

### Arduino IDE

1. In the Library Manager, install **puara-gestures** and **boost-embedded-190**.
2. Start your sketch with these lines, in this order:

   ```cpp
   #include <boost-embedded-190.h>
   #include <puara-gestures.h>
   ```

*File > Examples > puara-gestures* has a sketch for each descriptor and utility. We compile them all for the ESP32. The boards without a C++ standard library, such as the Arduino Uno, cannot run them.

### PlatformIO

Boost comes with the library:

```ini
lib_deps =
  https://github.com/Puara/puara-gestures.git#v1.2.0
build_unflags = -std=gnu++11
build_flags = -std=gnu++17
```

The last two lines are for the platforms that still compile C++11 by default, such as `espressif32` with version 2 of the Arduino core.

### CMake

Clone the library with its submodules (Boost and Eigen), or add it as a submodule of your project:

```sh
git clone --recursive https://github.com/Puara/puara-gestures.git
```

```cmake
add_subdirectory(puara-gestures) # or FetchContent_MakeAvailable(puara-gestures)
target_link_libraries(my_app PRIVATE puara::gestures)
```

| Option | Default | Effect |
|---|---|---|
| `PUARA_GESTURES_BUNDLED_BOOST` | `ON` | `ON` uses the Boost headers in `3rdparty/`. `OFF` uses an existing `Boost::headers` target, or `find_package(Boost)`. |
| `PUARA_GESTURES_BUNDLED_EIGEN` | `ON` | `ON` uses `3rdparty/eigen`. `OFF` uses `Eigen3::Eigen` when found. |
| `PUARA_GESTURES_ENABLE_TESTING` | `ON` at top level | Builds the tests in `tests/`. |

## First steps

Create one object for each signal, call `update()` once for each new reading, and read its members:

```cpp
#include <puara/gestures.h>

puara_gestures::Jab jab;

void setup()
{
  jab.threshold = 2.5; // change of the acceleration that starts a jab, in the unit of the data
}

void loop()
{
  jab.update(readAccelerationY());
  if(jab.trigger)
    playNote(jab.direction); // +1 for a swing up, -1 for a swing down
}
```

The descriptors share these conventions:

- **Tied data.** Most classes accept a pointer to your variable (`Jab jab(&accelerationY)`), and `update()` without arguments then reads it.
- **Time.** The library reads its own clock. To give the time yourself (recorded data, a host, a test), add an argument to `update()`. `Tilt` and `Roll` always need it, and `Pointer` needs it for `smoothing`:

  | Classes | Argument |
  |---|---|
  | `Jab`, `Impact`, `Sweep`, `Segmenter`, `Stillness`, `Freefall`, `Rhythm`, `Combo` | time of the reading, in milliseconds |
  | `Spin`, `Derivative`, `Ribbon`, `Pointer`, `Tilt`, `Roll` | time since the previous reading, in seconds |

- **Events.** `trigger`, `strike`, `tap`, and the other events are true for one `update()`. The `intensity` of a gesture grows after its trigger, see [Reading the strength of a gesture](https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#reading-the-strength-of-a-gesture).
- **Axes.** `Tilt_Roll`, `Tilt`, `Roll`, `Heading`, and the orientation filters share the same right-handed axes: x to the front, y to the left, and z up. The accelerometer reads +1 g on the axis that points up.
- **Units.** Thresholds use the unit of your data. The angles are in radians, except in `Spin` (the unit of your gyroscope) and in `Heading` and `Pointer` (degrees).

## Utilities

`include/puara/utils` contains the smaller tools that the descriptors use. Their classes are in the namespace `puara_gestures::utils`, except those of `blobDetector.h` and of the orientation filters, which are in `puara_gestures`:

- `rollingminmax.h`: sliding minimum and maximum over a short window
- `leakyintegrator.h`: smooth decay and signal energy tracking
- `maprange.h`: scale one numeric range into another
- `normalizer.h`: auto-ranging normalizer that maps a signal of unknown range to 0..1 from its own extremes
- `smooth.h`: moving average smoothing
- `oneeuro.h`: 1€ filter (speed-adaptive smoothing for noisy interactive input)
- `peakdetector.h`: streaming local maxima and minima (peaks and troughs) with a noise guard
- `threshold.h`: clamp values inside a range
- `schmitttrigger.h`: two-threshold hysteresis gate for on and off states without chatter
- `wrap.h`: angle wrapping and unwrapping
- `zones.h`: range of a signal divided into numbered zones, with hysteresis at the edges
- `discretizer.h`: detect value changes
- `numpad.h`: direction of a stick or a D-pad as a digit of the numeric keypad, with a dead zone and hysteresis
- `circularbuffer.h`: fixed-size history storage
- `blobDetector.h`: contiguous touched regions (blobs) in a 1D touch array, with their start, size and centre
- `chrono.h`: the monotonic clock the descriptors use (milliseconds and microseconds)
- `neutralPose.h`: correction of a sensor that is mounted at an angle, used by the `tare()` of the orientation descriptors
- `gyroCalibration.h`: gyroscope bias from readings taken at rest, with a check that the device did not move
- `calibration.h`: calibrations that need Eigen. `ImuCalibration` finds the axes, the units, and the errors of any IMU from one movement, and `ImuCalibrationGuide` leads a performer through it (see the [guide](https://github.com/Puara/puara-gestures/blob/main/docs/imu-calibration.md)). `EllipsoidCalibration` corrects a magnetometer or an accelerometer alone, and `GyroAlignment` a gyroscope. `Embedded_Magnetometer_Calibration` scales each axis of the magnetometer from its minimum and maximum, which is lighter and less accurate
- `madgwickQuaternion.h`, `mahonyQuaternion.h` and `kalmanQuaternion.h`: orientation quaternions fused from 9-DoF IMU data, or from 6-DoF data when the magnetometer reads zero
- `orientationFilter.h`: what the three filters share, with the axes they expect
- `rotation.h`: operations on vectors and quaternions (namespace `rotation_math`)

## Documentation

- [Examples](https://github.com/Puara/puara-gestures/blob/main/docs/examples.md): one short example for each descriptor
- [Arduino sketches](https://github.com/Puara/puara-gestures/tree/main/examples/arduino): a complete sketch for each descriptor and utility
- [Calibration of an IMU](https://github.com/Puara/puara-gestures/blob/main/docs/imu-calibration.md)
- [Sweep and Jab: choosing between them](https://github.com/Puara/puara-gestures/blob/main/docs/sweep.md)
- [Combo: recognizing sequences of inputs](https://github.com/Puara/puara-gestures/blob/main/docs/combo.md)
- [Pointing at a dome or a screen](https://github.com/Puara/puara-gestures/blob/main/docs/pointer.md)
- [API reference](https://puara.github.io/puara-gestures/) (Doxygen, built from `main`)
- [Changes between versions](https://github.com/Puara/puara-gestures/blob/main/CHANGELOG.md)

## Contributing

`development` collects the changes for the next release, so open pull requests against it. To run the tests:

```sh
cmake -B build
cmake --build build
ctest --test-dir build
```

A new descriptor needs the following parts:

1. a header in `include/puara/descriptors`, included from `include/puara/gestures.h`, with a comment on each public member and an example
2. a test in `tests/descriptors`, added to `tests/CMakeLists.txt`
3. a sketch in `examples/arduino/descriptors`, which CI compiles
4. a line in the table of this page, a section in `docs/examples.md`, and an entry in `CHANGELOG.md`

The code style is in `.clang-format`, and [tests/README.md](https://github.com/Puara/puara-gestures/blob/main/tests/README.md) describes the tests on a simulated ESP32.

## License

MIT, see [LICENSE](https://github.com/Puara/puara-gestures/blob/main/LICENSE).

[ex-jab]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#jab
[ex-jab3d]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#jab3d
[ex-impact]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#impact
[ex-sweep]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#sweep
[ex-shake]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#shake
[ex-freefall]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#freefall
[ex-envelope]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#envelope
[ex-segmenter]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#segmenter
[ex-stillness]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#stillness
[ex-derivative]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#derivative
[ex-tilt_roll]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#tilt_roll
[ex-tilt-and-roll]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#tilt-and-roll
[ex-spin]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#spin
[ex-heading]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#heading
[ex-pointer]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#pointer
[ex-button]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#button
[ex-brushrubdetector]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#brushrubdetector
[ex-toucharraygesturedetector]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#toucharraygesturedetector
[ex-ribbon]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#ribbon
[ex-multitouch]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#multitouch
[ex-breath]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#breath
[ex-rhythm]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#rhythm
[ex-combo]: https://github.com/Puara/puara-gestures/blob/main/docs/examples.md#combo
[sweep-guide]: https://github.com/Puara/puara-gestures/blob/main/docs/sweep.md
