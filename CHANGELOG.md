# Changelog

## Unreleased

### Breaking changes

`Roll` and `Tilt` use an orientation filter of this library in place of IMU_Sensor_Fusion (#67, #79). That library is under the GPL-2.0, and this one is under the MIT licence. The new filter also corrects three problems:

- The gyroscope turned the angles the wrong way on some axes, with every arrangement of the sensor axes we tried except one. On simulated hand motion with right-handed axes, the angles were 30 to 55 degrees off on average (2 degrees now).
- `Tilt` returned `PI/2 * sin(angle)`. A real tilt of 30 degrees read 45 degrees, and it now reads 30 degrees. Mappings tuned on the earlier values need a new range.
- The first seconds crept up from 0. The first sample now sets the angle.

`Heading` uses the same axes as `Roll` and `Tilt` (X to the front, Y to the left, Z up). It expected Z down, so on an IMU whose Z axis points up the heading turned the wrong way (east read 270 degrees).

What to change in your code:

- `Heading`: give it the readings of the IMU in the axes of `Roll` and `Tilt`. If your code already converted them to a Z axis that points down, remove the conversion. `Heading::pitch` is now positive when the X axis points up, as in `Tilt`.
- `IMU_Orientation` is gone. Use `Roll`, `Tilt`, `Heading`, or one of the quaternion filters, or include IMU_Sensor_Fusion in your own project.
- `Roll::orientation` and `Tilt::orientation` are a `MahonyQuaternionFilter`.
- The accelerometer and the gyroscope have to use the same right-handed axes (see `OrientationFilter`). On the LSM9DS1, whose axes are left-handed, change the sign of the X axis of both sensors.
- The magnetometer has no effect on `Roll` and `Tilt` anymore. `roll()` and `tilt()` accept a call without it.
- In CMake, `puara::gestures` is an interface library, since nothing is left to compile.

### Added

- `tare()` in `Tilt`, `Roll`, `Tilt_Roll`, `Heading` and the orientation filters: the current pose becomes the level one, for a sensor mounted at an angle or for the rest pose of a performer (#171).
- `center()` in `Heading` and the orientation filters: the current heading becomes 0 (#171).
- `utils::NeutralPose`, the correction behind `tare()`. It also learns where the front of the instrument is, from a second pose.
- `utils::ImuCalibration`, which calibrates any IMU from one movement (#78). It finds the order, the signs, and the units of the axes, the errors of the magnetometer and the accelerometer, and the scale and the offset of the gyroscope. `save()` and `restore()` keep the result after a restart, `mount()` turns the readings into the axes of the instrument, and `disturbed()` detects a magnet or steel near the device. We tested it on simulated IMUs only. `docs/imu-calibration.md` gives its precision.
- `utils::ImuCalibrationGuide`, which leads a performer through the calibration and says what went wrong. The Arduino example `imuCalibration` uses it, and only needs the function that reads your sensor.
- `utils::GyroAlignment`, the part of `ImuCalibration` that calibrates a gyroscope from the movement that another sensor sees.
- `utils::EllipsoidCalibration`, the part of `ImuCalibration` that calibrates one sensor (a magnetometer or an accelerometer) by fitting an ellipsoid to its readings. It refuses a calibration when the readings miss some directions or are not on an ellipsoid.
- `utils::Zones`, which divides the range of a signal into numbered zones without flickering at the edges (#164). It turns a pressure or a position into inputs for `Combo`, or a slider into a choice of presets.
- `Combo::group()` and `Combo::set()`, for an input that is in one state among several (a touch zone, a hand shape). A new state ends the previous one, and `zone1&jab` accepts a jab at any time while the zone lasts (#164).
- `Combo::value()`, the value of each step of the command that fired. `press()`, `event()`, and `set()` accept it after the time (#164).
- `OrientationFilter`, the base class of the three quaternion filters. It adds `startFrom()` (start from the orientation that the accelerometer and the magnetometer show), `updateWithPeriod()` (time step in seconds), `startOrUpdate()` (both in one call) and `up()` (direction of up seen by the device).
- `Roll::reset()` and `Tilt::reset()`.
- Arduino examples for `Jab2D`, `Spin3D` and `PointerPlane`.
- `utils::Numpad::hysteresisRatio` (0.2 by default), the share of `deadzone` that the stick has to go back to return to neutral.

### Changed

- `Combo`: the matching code is split into short functions, with a description of how a command is found. The results are the same, checked on 43 million simulated updates.
- `MadgwickQuaternionFilter`, `MahonyQuaternionFilter` and `KalmanQuaternionFilter` are written again from the published algorithms, with vector operations and a common base class. The members keep their names. The accuracy on simulated motion is the same or slightly better, because each filter applies the gyroscope before it compares the result with the other sensors.
- `MahonyQuaternionFilter`: the magnetometer weighs as much as the accelerometer. It had half the weight.
- `MahonyQuaternionFilter::integralFB` is a `Coord3D` (it was a `Quaternion` with an unused `w`).
- The three filters take the orientation from the accelerometer and the magnetometer after a pause of more than 0.25 seconds, and a time that goes back only restarts their clock.
- The Madgwick and Mahony filters follow the gyroscope when the accelerometer reads (0, 0, 0). They skipped the sample.
- The vector and quaternion helpers of `pointer_math` moved to `puara/utils/rotation.h` (namespace `rotation_math`). The `pointer_math` names still work.

### Fixed

- `KalmanQuaternionFilter`: without a magnetometer, the accelerometer corrects the tilt. The filter ignored the accelerometer in that case and drifted with the gyroscope.
- `Button`: `tap`, `doubleTap` and `tripleTap` are set for one update, as documented. They stayed set through the next press when it started on the update right after the report, so a fast player had a tap counted several times. Four releases or more now clear the three flags.
- `utils::Numpad`: a stick resting at the edge of the dead zone no longer alternates between neutral and its direction. `Combo` read those changes as repeated inputs, dashes included.
- `Rhythm`: the tempo follows a player who speeds up or slows down by more than a quarter of the beat. It kept the earlier tempo until a silence of `timeout` milliseconds. Three similar intervals in a row now set the new pulse, except within 10 % of a multiple or a subdivision of the beat (half notes, eighths, triplets).
- `Pointer`: with `smoothing`, the first update goes to its direction at once. It glided from the front.
- `MadgwickQuaternionFilter`: one term of the magnetometer correction used the wrong axis. The orientation of a device both tilted and turned settled several degrees away (up to 12 degrees over 300 simulated poses, 0.1 degree now). The accelerometer and gyroscope mode was correct.
- The Madgwick and Mahony filters no longer declare unused variables, and the library compiles without a warning with `-Wall -Wextra`.

### Documentation

- The README is shorter. It starts with a table that helps choose a descriptor, explains the installation in the Arduino IDE, in PlatformIO and with CMake, and lists the conventions that the descriptors share (such as which `update()` takes milliseconds and which takes seconds). The examples of each descriptor moved to `docs/examples.md`.
- `Impact`, `Jab` and `Sweep`: the documentation and the examples read `intensity` when the gesture triggers, before it reaches its peak. They now say so, and `docs/examples.md` shows how to wait for the peak.
- `docs/pointer.md`: the calibration of `Pointer` corrects a sensor mounted at an angle around one direction only. The guide said that it removes the error.
- `docs/pointer.md`: how to use `Pointer` with the orientation filters, tested on simulated readings.
- The library declares `boost-embedded-190` as a dependency, so the Arduino IDE offers to install it.
- The README is the first page of the Doxygen site, which was empty.
- Corrections in the examples of `Button`, `Freefall`, `Stillness`, `Pointer` and `Jab2D`, and in the comments of `Rhythm`, `Tilt_Roll`, `Shake` and `BrushRubDetector`.

## 1.2.0

This release adds the `Combo` and `Sweep` descriptors and the `Numpad` utility, fixes two bugs in `Button`, and adds missing comments, examples, and README entries.

### Added

- `Sweep`: one trigger when a continuous signal moves by more than `threshold` within `windowMs` milliseconds, with its direction, its size, a low-pass filter (`smoothMs`), a minimum interval and a choice of direction (`watch`). It suits gestures read from a position, such as an arm that drops. `docs/sweep.md` compares it with `Jab` (#155).
- `Combo`: one trigger when a sequence of inputs is completed in time (#160, #163). Commands use the numpad notation of fighting games extended with named symbols (`236A`, `[4]6A`, `A&B`, `jabX+ > doubletap`), so any descriptor can feed it. It reports the command, its speed, and the progress of the command being played. `docs/combo.md` describes the notation and the timing rules.
- `utils::Numpad`: turns a stick or four direction buttons into numpad directions, with a dead zone, hysteresis, and a mirror option (#163).

### Fixed

- `Button`: `update()` takes a `double` and `threshold` is a `double`. A fractional threshold was truncated (0.5 became 0, so every input counted as pressed), a fractional input such as 0.7 was truncated to 0, and a negative input counted as pressed because it was compared as an unsigned number (#159).
- `Button`: the release of a hold set the unsigned `count` to -1. When `countInterval` was longer than the hold, `count` read 4294967295 until the tap window closed, and a tap in that window was lost. The release now sets `count` to 0 (#162).

### Documentation

The changes below come from #161.

- Every public member of `Button`, `Shake`, `Spin3D`, the Madgwick, Mahony and Kalman filters, `Embedded_Magnetometer_Calibration`, `LeakyIntegrator`, `Tilt`, `Roll`, `BrushRubDetector` and `structs.h` has a comment. The filters state their units, their return values and that their frame is not yet checked against `Pointer`.
- `MultiTouch` and the README say to call `reset()` before the first update of a new gesture. Called at that moment, `anchor()` keeps the previous geometry and `scale` stays at 1.
- Fixed examples: the Madgwick example includes `puara/utils/madgwickQuaternion.h`, and the magnetometer calibration example reads the result from `myCalIMU.magn`.
- `Spin3D` has an example.
- The README lists every descriptor and utility, and has examples for `Tilt` and `Roll`, `BrushRubDetector` and `TouchArrayGestureDetector`.
- The Doxygen site includes `docs/sweep.md` and shows the version of `library.properties`.

## 1.1.1

This release fixes the direction of `Spin` with clang 19 and the build of the Doxygen documentation.

### Fixed

- `Spin` and `Spin3D` set `direction` to 0 for a negative rate when built with clang 19 at `-O1` or above (an optimizer bug in LLVM 19). The direction now comes from the sign bit, which gives the same values with clang 19, clang 22, and GCC (#157).
- The PDF build of the Doxygen documentation stopped on the Greek letter θ in `docs/pointer.md`, so the HTML documentation on GitHub Pages stayed at its July version (#156).

### Changed

- The Doxygen workflow deploys the HTML documentation when the PDF build fails (#156).
- The README, the `Jab` documentation, and this CHANGELOG name version 1.0.0 of the Arduino library (tag `v1.0` of puara-gestures-arduino) as the one that keeps the earlier `Jab` (#156).

## 1.1.0

This release adds 13 descriptors and 6 utility classes, reports each `Jab` as an event, and fixes bugs in `LeakyIntegrator`, `Spherical`, `Brush`, `RollingMinMax`, and the orientation filter that `Roll` and `Tilt` use. The new classes come with host tests, and most of them with an Arduino example.

### Breaking changes

`Jab`, `Jab2D` and `Jab3D` now report each jab as an event, with its direction and strength. Code written for the earlier behaviour still compiles, but it gets different values:

- `Jab::threshold` is a `double`. It was an `int`, which truncated a threshold such as 2.5 to 2.
- `current_value()` returns the range of the window signed by the direction of the jab while the jab lasts, then 0. Before, it kept the last range above the threshold until the next jab.
- The sign gives the direction of the swing that started the jab (positive for a swing up, negative for a swing down), whatever the rest value of the axis, gravity included. Before, the value was negative only when both the minimum and the maximum of the window were negative.

Projects that need the earlier behaviour can stay on v0.2.0, or on commit `30eaf89` (the last state of `development` before this change, where `jab.h` differs from v0.2.0 only in its documentation). For instance:

- PlatformIO: `lib_deps = https://github.com/Puara/puara-gestures.git#v0.2.0`
- CMake FetchContent: `GIT_TAG v0.2.0`
- git submodule: `git -C <path-to-puara-gestures> checkout v0.2.0`
- Arduino IDE: version 1.0.0 of puara-gestures in the Library Manager (tag `v1.0` of Puara/puara-gestures-arduino)

### Added

#### Descriptors

- `Breath`: envelope, blowing gate, articulation (tonguing), and blow or draw polarity from a breath pressure sensor (#127).
- `Derivative`: velocity, acceleration, and jerk of a continuous signal (#128).
- `Envelope`: amplitude follower with separate attack and release (#121).
- `Freefall`: detection of weightlessness and drops, with the length of the fall (#133).
- `Heading`: tilt-compensated compass heading from accelerometer and magnetometer data (#125).
- `Impact`: detection of percussive strikes (#122).
- `MultiTouch`: pinch and spread, twist, and pan from two touch points (#126).
- `Pointer`, `PointerSphere`, and `PointerPlane`: pointing direction from a device orientation, with calibration during use, projected onto a sphere (a dome) or a plane (a screen) (#137). `docs/pointer.md` describes the design and the calibration gestures.
- `Rhythm`: frequency, tempo, time signature, and subdivision of discrete inputs such as button taps (#118).
- `Ribbon`: position, slide velocity, direction, and taps on a 1D touch strip (#134).
- `Segmenter`: segmentation of a movement into phrases (#129).
- `Spin` and `Spin3D`: rotation speed, accumulated angle, and turn count from gyroscope data (#124).
- `Stillness`: detection of a device held still (#130).

`Freefall`, `Impact`, `Rhythm`, `Segmenter`, and `Stillness` also take the time of each sample in milliseconds (`update(value, timeMs)`), for recorded data or a host clock (#138, #143).

#### Utilities

- `OneEuro`: the 1€ filter (low-pass smoothing that adapts its cutoff to the speed of the signal) (#120).
- `SchmittTrigger`: gate with hysteresis (#123).
- `PeakDetector`: local maxima and minima (#131).
- `Normalizer`: auto-ranging of a signal to an output range (#132).
- `MapRangeImpl<T>`: `MapRange` with its ranges stored and computed in any numeric type (#149). Its documentation explains the integer truncation and the overflow on boards with a 16-bit `int` (#75).
- `GyroCalibration`: gyroscope bias from readings taken at rest, with a check that the device did not move (#152, #116).

#### Jab

- `Jab`: `trigger` (true only on the update where a jab starts), `direction`, `intensity` (largest range of the last jab), `count`, `minInterval` (milliseconds between two jabs), `window()` (window length in samples, 10 by default), `reset()` and `update(value, timeMs)` for recorded data or a host clock.
- `Jab2D` and `Jab3D`: `update(reading, timeMs)`, `window()`, `minInterval()`, `triggered()`, `strongest()` (the axis that jabbed hardest on the last update), `magnitude()` (sqrt of the summed squares of the per-axis values, one value for a jab in any direction, #49) and `reset()`.

#### Build, examples, and documentation

- A root `CMakeLists.txt` with the `puara::gestures` target, and options to use the bundled or an existing Boost and Eigen (#142, #76). CI builds `tests/cmake-consumer` against it with both Boost settings.
- Arduino examples for the new classes (except `Spin3D` and `PointerPlane`), and for `BrushRubDetector`, `Roll`, `Shake`, `Tilt_Roll`, and `TouchArrayGestureDetector` (#144, #96, #99, #100, #101, #103).
- A README section for each new class.

### Changed

- `Smooth` keeps its history in a `boost::circular_buffer` (#151, #58). Its output is the same within rounding (a comparison over random readings, sizes, and clears differed by at most 3e-13).
- `RollingMinMax` finds its range with `boost::minmax_element` (#150, #69).
- `MapRange` derives from `MapRangeImpl<double>`. Code that uses `MapRange` needs no change.
- The classes that need milliseconds call `utils::getCurrentTimeMilliseconds()` directly (#83, #84, #147). The timestamps do not change.
- The descriptor tests moved to one file per descriptor in `tests/descriptors/` (#135). The tests of the new time-based descriptors pass explicit times and no longer wait on the clock (#138, #143).
- The Arduino library is published only from pushes to `main`. Other branches run the generate, compile, and lint jobs as checks.

### Fixed

- `LeakyIntegrator::integrate()` now uses its `oldValue` and `freq` arguments and updates `timerValue`. It read the members `old_value` and `frequency` and updated the member `timer` (#140, #136, #82).
- Copying a `Spherical` bound the `yaw`, `pitch`, and `r` aliases of the copy to the original. They now refer to the copy's own fields (#141, #139).
- A negative `Brush` was reset to 0 at the first pause, and the next stroke started from the old integrator history, so `Brush` grew across pauses in the negative direction. It now decays like a positive one, and `reset()` also clears the integrator history (#145).
- The bundled IMU_Sensor_Fusion (the orientation filter that `Roll` and `Tilt` use) estimated the y and z gyroscope bias from the x axis. It now has the upstream fix (#153, malloch/IMU_Sensor_Fusion#8).
- `RollingMinMax` compiles as C++17 without warnings (it used C++20 designated initializers) and starts `current_value` at zero before the first `update()` (#150).
- The `jab` and `tilt` Arduino examples compile for the ESP32 (#144).

### Removed

- `Jab2D::frequency()` and `Jab3D::frequency()`. They were declared without a definition, so any call failed at link time.
