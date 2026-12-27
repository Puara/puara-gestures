# Examples

One short example for each descriptor. Declare the object once, set its parameters in `setup()`, and repeat the rest in the loop. Functions such as `readSlider()` or `playNote()` stand for your own code. All the examples need this line:

```cpp
#include <puara/gestures.h> // in the Arduino IDE: boost-embedded-190.h, then puara-gestures.h
```

Complete sketches for every descriptor and utility are in [`examples/arduino`](../examples/arduino).

## Jab

A punch, a flick, or a jab in the air, from the acceleration of one axis. Gravity does not need to be removed.

```cpp
puara_gestures::Jab jab;
jab.threshold = 2.5; // range of the window that starts a jab, in the unit of the data

// once per new sample:
jab.update(readAccelerationY());
if(jab.trigger)
  onJab(jab.direction); // +1 for a swing up, -1 for a swing down
double value = jab.current_value(); // signed range while the jab lasts, then 0
```

`jab.intensity` keeps growing after `trigger`, see [Reading the strength of a gesture](#reading-the-strength-of-a-gesture).

## Jab3D

The same on three axes. `Jab2D` works the same way with two.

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

## Shake

The energy of a shaken device on three axes. `Shake` and `Shake2D` take one and two axes. Remove gravity from the acceleration first, because a constant 1 g counts as energy.

```cpp
puara_gestures::Coord3D accel{0.0, 0.0, 0.0};
puara_gestures::Shake3D shake3d(&accel);
shake3d.threshold(0.2);
shake3d.frequency(0);

accel.x = readAccelerationX(); // without gravity
accel.y = readAccelerationY();
accel.z = readAccelerationZ();
shake3d.update();
auto energy = shake3d.current_value();
```

## Spin

The speed and the number of turns from one axis of a gyroscope. `Spin3D` takes three.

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

## Heading

A compass that stays right when the device is tilted. The accelerometer and the magnetometer use the axes of `Tilt` and `Roll`, with x to the front, y to the left, and z up.

```cpp
puara_gestures::Imu9Axis imu;
puara_gestures::Heading heading(&imu);
heading.declination = -14.5; // your local magnetic declination, degrees

imu.accl = readAccel();
imu.magn = readMag(); // calibrated, see below
heading.update();
double bearing = heading.heading; // degrees, 0 = north, 90 = east
```

A heading multiplies the errors of its sensors. In Montreal, 1 degree of error in the magnetometer or in the accelerometer can turn the heading by almost 3 degrees. `ImuCalibration` corrects the magnets and the steel of the instrument, the offset of the accelerometer, and the turn between the axes of the two sensors:

```cpp
puara_gestures::utils::ImuCalibration calibration;

// while the performer turns the instrument slowly in every direction,
// for about 30 seconds:
calibration.add(readImu());

// then, once. It returns false when the readings are not good enough:
bool good = calibration.fit();

// on every reading:
imu = calibration.apply(readImu());
```

Declare the calibration as a global variable, as above. It takes 4.4 kB, and `fit()` needs another 4 kB of stack. An ESP32 sketch has 8 kB of stack, so a calibration declared inside `loop()` restarts the board.

After a success, compare `calibration.inclination` to the inclination of the magnetic field in your city (about 70 degrees in Montreal). When `fit()` returns false, these values tell why:

| Large value | Cause |
|---|---|
| `calibration.accl.error` | the movement was too fast |
| `calibration.magn.error` | metal nearby disturbed the readings |
| `accl.uncertainty`, `magn.uncertainty`, or `uncertainty` | some directions are missing |

A speaker or a steel structure near the performer turns the heading, and a calibration cannot correct it. `disturbed()` detects it, and an orientation filter can then follow the gyroscope until the field is right again:

```cpp
if(calibration.disturbed(imu.magn, filter.quaternion))
  imu.magn = {};
filter.update(imu);
```

For a magnetometer alone, use `utils::EllipsoidCalibration`.

## Tilt_Roll

The two angles from an accelerometer alone. They are right while the device is at rest or moves slowly.

```cpp
puara_gestures::Tilt_Roll simple;
simple.update(readAccel());
double roll = simple.current_roll_value(); // radians, 0 when the y axis points up
double tilt = simple.current_tilt_value(); // radians, the elevation of the x axis
```

## Tilt and Roll

The same angles, which also stay right while the device moves.

```cpp
puara_gestures::Tilt tilt;
puara_gestures::Roll roll;

puara_gestures::Coord3D accel = readAccel();
puara_gestures::Coord3D gyro = readGyro(); // degrees/second
double period = 0.01;                      // seconds since the last sample

double t = tilt.tilt(accel, gyro, period); // radians
double r = roll.roll(accel, gyro, period);
```

`roll.unwrap(r)` removes the jump at half a turn, so that several turns keep counting. `smooth()` averages the last 50 values, which makes the angle steadier and delays it. Each class runs its own `MahonyQuaternionFilter`, which also learns the bias of the gyroscope. The accelerometer and the gyroscope have to use the same right-handed axes (see [`OrientationFilter`](../include/puara/utils/orientationFilter.h)).

## Neutral pose and heading zero

`tare()` makes the current pose the level one. Use it when the sensor is mounted at an angle in the instrument, or when the performer does not hold the instrument flat. `Tilt`, `Roll`, `Tilt_Roll`, `Heading`, and the orientation filters have it. `center()` makes the current heading 0, in `Heading` and in the filters.

```cpp
// when the performer presses a button, with the instrument at rest:
tilt.tare();                // the tilt reads 0 in this pose
roll.tare();                // the roll reads PI/2, as for a device that lies flat
heading.tare();             // first, because it can change the heading
heading.update(accel, magn);
heading.center();           // this direction reads 0
```

`tare()` takes the front from the X axis of the sensor. For a sensor that is also turned to a side or upright, show both the level pose and the front, and copy the result into the descriptors:

```cpp
puara_gestures::utils::NeutralPose mounting;

mounting.setLevel(readAccel()); // the instrument lies flat, at rest
// then, with the front of the instrument raised by about 30 degrees:
if(mounting.setFront(readAccel()))
{
  tilt.orientation.neutral = mounting;
  roll.orientation.neutral = mounting;
  heading.neutral = mounting;
}
```

Save `mounting.rotation` and `mounting.front` to restore the calibration after a restart.

## BrushRubDetector

A brushing stroke and a rubbing movement along a strip, from a position between 0 and 1. A step larger than 1 counts as no movement, so scale the readings of a sensor that counts from 0 to 1023.

```cpp
puara_gestures::BrushRubDetector detector;

detector.update(stripPosition()); // e.g. 0..1 along the strip
double brush = detector.brush.value; // signed, follows the stroke
double rub = detector.rub.value;     // grows with back-and-forth movement
```

## TouchArrayGestureDetector

The same gestures on a row of separate touch sensors.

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

## MultiTouch

Pinch, twist, and pan from two touch positions.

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

## Ribbon

Position, slides, and taps on a touch strip.

```cpp
puara_gestures::Ribbon ribbon;

bool touched = ribbonTouched();
double pos = ribbonPosition(); // e.g. 0..1
ribbon.update(pos, touched);

double pitch = ribbon.position;  // absolute position
double slide = ribbon.velocity;  // glissando speed
if (ribbon.tap) triggerNote();   // quick, short touch
```

## Button

Taps, double taps, triple taps, and holds from a button, or from any level that crosses `threshold`.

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

## Combo

One trigger when a sequence of inputs is completed in time.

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

The steps can also be gestures reported by other descriptors, such as a jab followed by a double tap. The [Combo guide](combo.md) shows how, and describes the notation, the timing rules, and their limits.

## Rhythm

Tempo, figures, and the position in the bar from repeated inputs.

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

## Envelope

A smooth level that rises and falls with a signal.

```cpp
puara_gestures::Envelope envelope;
envelope.attack = 0.6;   // rise fast
envelope.release = 0.05; // fall slowly
envelope.rectify = true; // follow |value| of a bipolar signal

envelope.update(readAccelerationMagnitude());
double loudness = envelope.current_value();
```

## Impact

One trigger per hit on a surface or on the device, from a magnitude (of the acceleration, or of a piezo).

```cpp
puara_gestures::Impact impact;
impact.threshold = 2.0;        // magnitude to fire a strike
impact.releaseThreshold = 0.8; // must fall below this to re-arm
impact.minInterval = 30;       // ms refractory (0 = hysteresis only)

impact.update(readAccelerationMagnitude());
// or impact.update(value, timeMs) with timestamps from your own clock
if (impact.strike) {
    triggerNote();
}
```

### Reading the strength of a gesture

`trigger` and `strike` come as soon as the signal passes the threshold, and the signal is still rising at that moment. `intensity` then follows it up to the peak. A note that needs the real strength has to wait a few milliseconds:

```cpp
puara_gestures::Impact drum;
unsigned long long strikeTime = 0; // 0 when no hit is waiting

drum.update(readAccelerationMagnitude());
const auto now = puara_gestures::utils::getCurrentTimeMilliseconds();
if (drum.strike) strikeTime = now;
if (strikeTime != 0 && now - strikeTime >= 10) {
    triggerNote(drum.intensity);
    strikeTime = 0;
}
```

The same holds for `Jab` and `Sweep`. For a sweep, the peak comes when the movement ends.

## Breath

Loudness, notes, and tonguing from a pressure sensor.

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

## Derivative

Speed, acceleration, and jerk of a position.

```cpp
double position = 0.0;
puara_gestures::Derivative derivative(&position);

position = readSlider();   // smooth the input first for musical results
derivative.update();
double speed = derivative.velocity;     // 1st derivative
double accel = derivative.acceleration; // 2nd
double jerk  = derivative.jerk;         // 3rd
```

## Segmenter

The start, the end, and the duration of movement phrases, from any activity signal.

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

## Stillness

The moments when a performer holds still.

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

## Sweep

An arm that drops or rises, or a fader thrown to one end, from a position.

```cpp
puara_gestures::Sweep drop;
drop.threshold = 54.0;   // change that starts a sweep, in the unit of the data
drop.windowMs = 600;     // ms the change may take
drop.smoothMs = 120;     // low-pass filter (0 = off)
drop.minInterval = 1500; // ms between two sweeps
drop.watch = puara_gestures::Sweep::Down; // Up, Down or Both

drop.update(readElevation());
// or drop.update(value, timeMs) with timestamps from your own clock
if (drop.trigger) startSection();
```

The [Sweep and Jab guide](sweep.md) compares the two detectors and helps choose one.

## Freefall

A device that is thrown or let go, from its total acceleration (gravity included).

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

## Pointer

Where a handheld device points, on a dome or on a screen.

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

The [pointer guide](pointer.md) explains the frames, the calibration gestures, the parallax of an off-centre seat and the 2D outputs.
