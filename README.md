# Puara Gestures

Puara Gestures is a lightweight C++ library for turning sensor data into useful motion features.
It is designed for embedded systems and real-time projects that need gesture-style signals from accelerometers, IMUs, touch arrays, and buttons.

## What this library gives you

- `Jab`, `Jab2D`, `Jab3D`: one trigger per jab with its direction and strength, on 1, 2 or 3 axes (the behaviour changed after v0.2.0, and after version 1.0.0 of the Arduino library, see [CHANGELOG.md](CHANGELOG.md)).
- `Shake`, `Shake2D`, `Shake3D`: smooth motion energy tracking for vibration and shaking.
- `Tilt` and `Roll`: orientation signals from 9DoF IMU data.
- `Spin`, `Spin3D`: rotation speed, accumulated angle and turn counting from gyroscope data.
- `Heading`: tilt-compensated compass heading (yaw) from accelerometer and magnetometer.
- `Tilt_Roll`: fast roll and tilt computation using accelerometer data only.
- `BrushRubDetector` (with `Brush` and `Rub`): brushing (a signed stroke) and rubbing (back-and-forth movement) along a touch strip or any position signal.
- `TouchArrayGestureDetector`: brush, rub and region averages for a 1D array of touch sensors.
- `MultiTouch`: pinch and spread (scale), twist (rotation) and pan from two touch positions.
- `Ribbon`: 1D touch-strip gestures (position, slide velocity and direction, and taps).
- `Button`: tap, double tap, triple tap, hold and press tracking from a button or any level that crosses a threshold.
- `Combo`: one trigger when a sequence of inputs is completed in time, such as a fighting-game motion (`236A`) or a jab followed by a double tap, with its speed and its progress.
- `Rhythm`: tempo, frequency, figure and subdivision, and beat and bar tracking from discrete inputs over time.
- `Envelope`: amplitude and energy follower with separate attack and release for any 1D signal.
- `Impact`: percussive strike detection with intensity from a magnitude signal.
- `Breath`: wind-controller features (envelope, blowing gate, tonguing, blow and draw) from a pressure sensor.
- `Derivative`: velocity, acceleration and jerk from a continuous position signal.
- `Segmenter`: split an activity signal into movement phrases (onset, offset and duration).
- `Stillness`: detect held-still moments and how long they last, from an activity signal.
- `Sweep`: one trigger when a position (an arm elevation, a slider, a distance) moves far enough within a given time, with its direction and size.
- `Freefall`: detect free-fall (near-weightless) moments and their duration from acceleration.
- `Pointer`, `PointerSphere` and `PointerPlane`: where a handheld device points (from a quaternion or the W3C angles of a phone browser), calibrated in use, and where that lands on a dome or a screen.
- `utils/`: reusable helpers for smoothing, thresholds, mapping, timing, orientation filters and sensor calibration (see [Utilities](#utilities)).

## Why it is useful

This library is made for people who want meaningful sensor features, not raw numbers.
Instead of reading raw acceleration or touch values, you can get:

- one trigger per jab, with its direction (swing up or down) and its strength
- shake energy that grows with movement and decays smoothly
- tilt and roll values ready for gesture use
- rotation speed and full-turn counts from a gyroscope
- a compass heading that stays stable even when the device is tilted
- touch brush/rub metrics
- pinch, twist and pan from two-finger touch positions
- ribbon/strip gestures: position, glissando speed and taps
- button interactions like taps and holds
- sequences of gestures (motion inputs, charges, a jab then a double tap) as one event each, with a speed for the velocity
- rhythmic features like tempo, subdivision and beat position from repeated inputs
- a smooth loudness-style envelope from any energy or motion signal
- percussive strikes with a velocity-like intensity, one trigger per hit
- breath control: loudness envelope, note on/off, tonguing and blow/draw
- velocity, acceleration and jerk from any position-like sensor
- phrase boundaries (gesture start/end and duration) from an activity signal
- arms that drop or rise, and faders thrown to one end, as events with a direction and a size
- held-still detection with a settle time, to freeze or snapshot on stillness
- free-fall detection for throw-, catch- or drop-activated gestures
- a pointing direction that stays on target without a magnetometer, and the cursor position on a dome or a screen

## Quick examples

### 1D Jab

```cpp
puara_gestures::Jab jab;
jab.threshold = 2.5; // range of the window that starts a jab, in the unit of the data

// once per new sample:
jab.update(readAccelerationY());
if(jab.trigger)
  onJab(jab.direction, jab.intensity); // direction: +1 swing up, -1 swing down
double value = jab.current_value();     // signed range while the jab lasts, then 0
```

### 3D Jab

```cpp
puara_gestures::Jab3D jab3d;
jab3d.threshold(2.0);
jab3d.window(5);         // samples in the window (10 by default)
jab3d.minInterval(300);  // ms between two jabs on one axis (0 by default)

jab3d.update(readAccelerationX(), readAccelerationY(), readAccelerationZ());
if(jab3d.triggered())
{
  int axis = jab3d.strongest(); // 0 X, 1 Y, 2 Z: the axis that jabbed hardest
}
double total = jab3d.magnitude(); // sqrt(x^2 + y^2 + z^2) while a jab lasts, then 0
```

### 3D Shake

```cpp
puara_gestures::Coord3D accel{0.0, 0.0, 0.0};
puara_gestures::Shake3D shake3d(&accel);
shake3d.threshold(0.2);
shake3d.frequency(0);

accel.x = readAccelerationX();
accel.y = readAccelerationY();
accel.z = readAccelerationZ();
shake3d.update();
auto energy = shake3d.current_value();
```

### Spin from a gyroscope axis

```cpp
double gyro_z = 0.0; // degrees/second
puara_gestures::Spin spin(&gyro_z);
spin.revolution = 360.0; // 360 for deg/s, 2*pi for rad/s
spin.deadzone = 1.0;     // ignore small rates as noise

gyro_z = readGyroZ();
spin.update();
double speed = spin.velocity; // signed rate
long turns   = spin.turns;    // completed full turns
```

### Compass heading (tilt-compensated)

```cpp
puara_gestures::Imu9Axis imu;
puara_gestures::Heading heading(&imu);
heading.declination = -14.5; // your local magnetic declination, degrees

imu.accl = readAccel();
imu.magn = readMag(); // calibrate the magnetometer for accuracy
heading.update();
double bearing = heading.heading; // degrees, 0 = north
```

### Tilt/Roll from accelerometer only

```cpp
puara_gestures::Tilt_Roll simple;
simple.update(0.0, 0.0, 1.0);
double roll = simple.current_roll_value();
double tilt = simple.current_tilt_value();
```

### Tilt and Roll from a 9-DoF IMU

```cpp
puara_gestures::Tilt tilt;
puara_gestures::Roll roll;

puara_gestures::Coord3D accel = readAccel();
puara_gestures::Coord3D gyro = readGyro(); // degrees/second
puara_gestures::Coord3D mag = readMag();
double period = 0.01;                      // seconds since the last sample

double t = tilt.smooth(tilt.tilt(accel, gyro, mag, period)); // radians
double r = roll.smooth(roll.unwrap(roll.roll(accel, gyro, mag, period)));
```

Each class runs its own fusion filter (from the IMU_Sensor_Fusion submodule).

### Brush and rub along a touch strip

```cpp
puara_gestures::BrushRubDetector detector;

detector.update(stripPosition()); // e.g. 0..1 along the strip
double brush = detector.brush.value; // signed, follows the stroke
double rub = detector.rub.value;     // grows with back-and-forth movement
```

### Touch array

```cpp
// 16 touch stripes, up to 4 blobs, 4 stripes in each edge region
puara_gestures::TouchArrayGestureDetector<4, 4> detector;
int touch[16] = {0}; // 1 where a stripe is touched

readTouchStripes(touch);
detector.update(touch, 16);
float coverage = detector.totalTouchAverage; // 0..1
float brush = detector.totalBrush;
float rub = detector.totalRub;
```

### Multi-touch pinch / twist

```cpp
puara_gestures::Coord2D finger1{}, finger2{};
puara_gestures::MultiTouch touch(&finger1, &finger2);

// when the second finger lands, call touch.reset() before the first update,
// so that update takes the new geometry as the reference
finger1 = readTouch(0);
finger2 = readTouch(1);
touch.update();

double zoom = touch.scale;    // pinch/spread factor (1.0 = reference)
double dial = touch.rotation; // twist since anchor, radians
auto   xy   = touch.center;   // midpoint (pan)
```

### Ribbon / touch strip

```cpp
puara_gestures::Ribbon ribbon;

bool touched = ribbonTouched();
double pos = ribbonPosition(); // e.g. 0..1
ribbon.update(pos, touched);

double pitch = ribbon.position;  // absolute position
double slide = ribbon.velocity;  // glissando speed
if (ribbon.tap) triggerNote();   // quick, short touch
```

### Button interaction

```cpp
puara_gestures::Button button;
button.countInterval = 300;
button.holdInterval = 500;

button.update(readDigitalInput());
if (button.tap) {
    // tap detected
}
if (button.hold) {
    // hold detected
}
```

### Combo (a sequence of inputs)

```cpp
puara_gestures::Combo combo;
puara_gestures::utils::Numpad stick;

// at setup:
int A = combo.symbol("A");
combo.add("hadouken", "236A");   // down, down-right, right, then A
combo.add("sonicboom", "[4]6A"); // hold left, then right and A

// in your loop:
stick.update(readStickX(), readStickY());
if (stick.changed) combo.direction(stick.value);
if (readDigitalInput()) combo.press(A); else combo.release(A);

combo.update();
// every call also accepts timestamps from your own clock, as in combo.update(timeMs)
if (combo.trigger) playNote(combo.index, combo.speed);
```

The steps can also be gestures reported by other descriptors, such as a jab followed by a double tap. The [Combo guide](docs/combo.md) shows how, and describes the notation, the timing rules, and their limits.

### Rhythm from repeated inputs

```cpp
int tap = 0;
puara_gestures::Rhythm rhythm(&tap);
rhythm.timeSignatureNumerator = 4;

// tap the same discrete input over time (e.g. a button)
tap = readDigitalInput();
rhythm.update();
// or rhythm.update(value, timeMs) with timestamps from your own clock

double tempo = rhythm.tempo;        // BPM
double freq  = rhythm.frequency;    // Hz
double fig   = rhythm.figure;       // 1 = beat, 0.5 = eighth, 2 = half note
int    sub   = rhythm.subdivision;  // 2 = eighths, 3 = triplet, 4 = sixteenths
unsigned beat = rhythm.beat;        // beat position inside the bar
```

### Envelope follower

```cpp
puara_gestures::Envelope envelope;
envelope.attack = 0.6;   // rise fast
envelope.release = 0.05; // fall slowly
envelope.rectify = true; // follow |value| of a bipolar signal

envelope.update(readAccelerationMagnitude());
double loudness = envelope.current_value();
```

### Impact / strike detection

```cpp
puara_gestures::Impact impact;
impact.threshold = 2.0;        // magnitude to fire a strike
impact.releaseThreshold = 0.8; // must fall below this to re-arm
impact.minInterval = 30;       // ms refractory (0 = hysteresis only)

impact.update(readAccelerationMagnitude());
// or impact.update(value, timeMs) with timestamps from your own clock
if (impact.strike) {
    triggerNote(impact.intensity); // one note-on per hit, with velocity
}
```

### Breath / wind control

```cpp
double pressure_raw = 0.0;
puara_gestures::Breath breath(&pressure_raw);
breath.onThreshold  = 0.1;
breath.offThreshold = 0.05;
breath.articulation = 0.15; // sharp-rise threshold for tonguing

pressure_raw = readPressureSensor();
breath.update();
double loudness = breath.pressure; // smooth envelope
if (breath.onset)   { /* note on */ }
if (breath.tongued) { /* re-articulate */ }
if (breath.ended)   { /* note off */ }
```

### Derivative (velocity / jerk)

```cpp
double position = 0.0;
puara_gestures::Derivative derivative(&position);

position = readSlider();   // smooth the input first for musical results
derivative.update();
double speed = derivative.velocity;     // 1st derivative
double accel = derivative.acceleration; // 2nd
double jerk  = derivative.jerk;         // 3rd
```

### Movement phrase segmentation

```cpp
double energy = 0.0;
puara_gestures::Segmenter phrase(&energy);
phrase.onThreshold  = 0.1;
phrase.offThreshold = 0.05;

energy = shake.current_value();
phrase.update();
// or phrase.update(value, timeMs) with timestamps from your own clock
if (phrase.onset)  { /* gesture started */ }
if (phrase.offset) { /* gesture ended, phrase.duration ms long */ }
```

### Stillness detection

```cpp
double activity = 0.0;
puara_gestures::Stillness stillness(&activity);
stillness.threshold  = 0.05; // activity below this counts as still
stillness.settleTime = 500;  // ms of quiet before "settled"

activity = shake.current_value();
stillness.update();
// or stillness.update(value, timeMs) with timestamps from your own clock
if (stillness.settled) snapshotPose();
```

### Sweep (an arm that drops)

```cpp
puara_gestures::Sweep drop;
drop.threshold = 54.0;   // change that starts a sweep, in the unit of the data
drop.windowMs = 600;     // ms the change may take
drop.smoothMs = 120;     // low-pass filter (0 = off)
drop.minInterval = 1500; // ms between two sweeps
drop.watch = puara_gestures::Sweep::Down; // Up, Down or Both

drop.update(readElevation());
// or drop.update(value, timeMs) with timestamps from your own clock
if (drop.trigger) startSection(drop.intensity);
```

The [Sweep and Jab guide](docs/sweep.md) compares the two detectors and helps choose one.

### Free-fall detection

```cpp
puara_gestures::Coord3D accel{};
puara_gestures::Freefall freefall(&accel);
freefall.threshold = 0.3; // g (near weightless)

accel = readAcceleration(); // in g
freefall.update();
// or freefall.update(accel, timeMs) with timestamps from your own clock
if (freefall.onset)  { /* dropped */ }
if (freefall.landed) { /* caught / landed, freefall.fallTime = length of the fall in ms */ }
```

### Pointing at a dome or a screen

```cpp
puara_gestures::Pointer pointer;
pointer.smoothing = 0.05; // seconds

// From a phone browser's deviceorientation event (alpha, beta, gamma in degrees)
// or from a fusion filter with pointer.update(quaternion, dt).
pointer.updateW3C(alpha, beta, gamma, dt);

// Calibration gestures: "I point at the front now", or hold, point at the
// frozen cursor and let go.
pointer.center(0.0);
pointer.beginAlign();
pointer.endAlign();

puara_gestures::PointerSphere dome;
dome.radius = 9.0;
dome.eye = {0.0, -3.0, -1.0}; // the user's seat, relative to the dome centre
dome.fov = 210.0;
if (dome.update(pointer.direction)) {
    drawCursor(dome.fisheye.x, dome.fisheye.y); // domemaster position, [-1, 1]
}

puara_gestures::PointerPlane screen;
screen.center = {0.0, 2.0, 0.0}; // 2 m in front of the user
screen.width = 1.6;
screen.height = 0.9;
if (screen.update(pointer.direction) && screen.inside) {
    drawCursor(screen.position.x, screen.position.y); // [-1, 1] across the screen
}
```

The [pointer guide](docs/pointer.md) explains the frames, the calibration gestures, the parallax of an off-centre seat and the 2D outputs.

## Utilities

The `include/puara/utils` folder contains small helpers for sensor and data processing tasks.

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
- `discretizer.h`: detect value changes
- `numpad.h`: direction of a stick or a D-pad as a digit of the numeric keypad, with a dead zone and hysteresis
- `circularbuffer.h`: fixed-size history storage
- `blobDetector.h`: contiguous touched regions (blobs) in a 1D touch array, with their start, size and centre
- `chrono.h`: the monotonic clock the descriptors use (milliseconds and microseconds)
- `gyroCalibration.h`: gyroscope bias from readings taken at rest, with a check that the device did not move
- `calibration.h` (`magnetometerCalibration_MinMaxScaling.h`): magnetometer hard-iron bias and soft-iron scaling from the minimum and maximum of each axis (needs Eigen)
- `madgwickQuaternion.h`, `mahonyQuaternion.h` and `kalmanQuaternion.h`: orientation quaternions fused from 9-DoF IMU data, with a 6-DoF fallback when the magnetometer reads zero (Madgwick and Mahony)

## Documentation

- API reference (Doxygen, built from `main`): https://puara.github.io/puara-gestures/
- [Sweep and Jab: choosing between them](docs/sweep.md): what each detector reads, the same gestures seen by both, and the settings of `Sweep`.
- [Combo: recognizing sequences of inputs](docs/combo.md): notation, symbols, timing, priority, and outputs of `Combo`, and the settings of `Numpad`.
- [Pointing at a dome or a screen](docs/pointer.md): conventions, calibration and projection for `Pointer`, `PointerSphere` and `PointerPlane`.

## Build

### Local build

The dependencies (Boost, Eigen and IMU_Sensor_Fusion) come as git submodules in `3rdparty/`.

```sh
git clone --recursive https://github.com/Puara/puara-gestures.git
cd puara-gestures
cmake -B build
cmake --build build
ctest --test-dir build
```

### Use from another CMake project

The root `CMakeLists.txt` defines the target `puara::gestures` (the header-only descriptors and utilities, plus the compiled IMU_Sensor_Fusion filter used by `Roll` and `Tilt`). It needs C++17.

```cmake
add_subdirectory(puara-gestures)   # a submodule, or FetchContent_MakeAvailable(puara-gestures)
target_link_libraries(my_app PRIVATE puara::gestures)
```

| Option | Default | Effect |
|---|---|---|
| `PUARA_GESTURES_BUNDLED_BOOST` | `ON` | `ON` uses the Boost headers in `3rdparty/`. `OFF` uses an existing `Boost::headers` target, or `find_package(Boost)`. |
| `PUARA_GESTURES_BUNDLED_EIGEN` | `ON` | `ON` uses `3rdparty/eigen`. `OFF` uses `Eigen3::Eigen` when found. Eigen is optional (only the magnetometer calibration utilities need it). |
| `PUARA_GESTURES_ENABLE_TESTING` | `ON` at top level | Builds the Catch2 tests in `tests/`. |

`tests/cmake-consumer` is a minimal project that uses the library this way, and CI builds it with both Boost settings.

### PlatformIO

Add this repo to `lib_deps`:

```ini
lib_deps =
  https://github.com/Puara/puara-gestures.git#v1.2.0
```

For IMU sensor fusion support also add:

```ini
lib_deps =
  https://github.com/Puara/puara-gestures.git#v1.2.0
  https://github.com/malloch/IMU_Sensor_Fusion.git
```

> For ESP32 + Arduino use `espressif32` and `arduino`.
> ESP-IDF may require copying `src` and `include` manually.

## Testing

This repo includes host Catch2 tests in `tests/` and an embedded PlatformIO test runner in `tests/platformio/src/main.cpp`.

## Contributing

Add a new gesture header to `include/puara/descriptors` and include it from `include/puara/gestures.h`.

## License

MIT, unless a file says otherwise.
