# Changelog

## Unreleased

### Breaking changes

`Jab`, `Jab2D` and `Jab3D` now report each jab as an event, with its direction and strength. Code written for the earlier behaviour still compiles, but it gets different values:

- `Jab::threshold` is a `double`. It was an `int`, which truncated a threshold such as 2.5 to 2.
- `current_value()` returns the range of the window signed by the direction of the jab while the jab lasts, then 0. Before, it kept the last range above the threshold until the next jab.
- The sign gives the direction of the swing that started the jab (positive for a swing up, negative for a swing down), whatever the rest value of the axis, gravity included. Before, the value was negative only when both the minimum and the maximum of the window were negative.

Projects that need the earlier behaviour can stay on v0.2.0, or on commit `30eaf89` (the last state of `development` before this change, where `jab.h` differs from v0.2.0 only in its documentation). For instance:

- PlatformIO: `lib_deps = https://github.com/Puara/puara-gestures.git#v0.2.0`
- CMake FetchContent: `GIT_TAG v0.2.0`
- git submodule: `git -C <path-to-puara-gestures> checkout v0.2.0`

### Added

- `Jab`: `trigger` (true only on the update where a jab starts), `direction`, `intensity` (largest range of the last jab), `count`, `minInterval` (milliseconds between two jabs), `window()` (window length in samples, 10 by default), `reset()` and `update(value, timeMs)` for recorded data or a host clock.
- `Jab2D` and `Jab3D`: `update(reading, timeMs)`, `window()`, `minInterval()`, `triggered()`, `strongest()` (the axis that jabbed hardest on the last update), `magnitude()` (sqrt of the summed squares of the per-axis values, one value for a jab in any direction, #49) and `reset()`.

### Removed

- `Jab2D::frequency()` and `Jab3D::frequency()`. They were declared without a definition, so any call failed at link time.
