# Sweep and Jab: choosing between them

`Sweep` (`include/puara/descriptors/sweep.h`) and `Jab` (`include/puara/descriptors/jab.h`) both compare the lowest and the highest values of a short window, and both report one event per gesture with a direction and a size. They read different signals and they suit different gestures. This guide describes `Sweep`, compares the two, and helps choose one. The headers document every member, and the same reference is on the [Doxygen site](https://puara.github.io/puara-gestures/).

## In short

| | `Jab` | `Sweep` |
|---|---|---|
| Question it answers | Did the performer strike the air, and which way? | Did this value travel far enough, fast enough, and which way? |
| Signal | Acceleration of one axis (`Jab2D` and `Jab3D` run two or three) | A position: an angle, a distance, a slider, a height |
| What starts an event | The range of the window (highest minus lowest) rises above `threshold` | The signal is more than `threshold` above the lowest value of the window (up) or below its highest value (down) |
| Window | Samples (`window()`, 10 by default) | Milliseconds (`windowMs`, 500 by default) |
| Call `update()` | Once per new sensor reading | Once per reading, or at any faster rate with the last reading repeated |
| Out and back | One event, with the direction of the first swing | Two events, one per direction |
| Choice of direction | Read `direction` after the trigger | Read `direction`, or set `watch` to `Up` or `Down` |
| Built-in smoothing | None | `smoothMs` (off by default) |
| Re-arms when | The range of the window is back to `threshold` or less | The change in that direction is back to half of `threshold` or less |

## How Sweep works

Sweep keeps the extremes of the signal over the last `windowMs` milliseconds. At each update it computes two changes:

- the rise (the current value minus the lowest value of the window)
- the fall (the highest value of the window minus the current value)

A sweep up starts when the rise goes above `threshold`, and a sweep down starts when the fall does. Because the two changes are separate, a raise and the drop that follows it are two sweeps, even when both are still in the window.

```
elevation
   90 |          ________
      |         /        \
      |        /          \
    0 |_______/            \____________
              ^ up         ^ down        time
```

While a sweep lasts, `current_value()` returns the change with its sign, and `intensity` keeps the largest change. Both are close to `threshold` when `trigger` is true, and they grow until the movement ends. When the signal stops moving, the change stays in the window for `windowMs` and then falls to 0. `current_value()` returns to 0 at that point.

The window and the threshold give the slowest movement that counts. With `threshold = 54` and `windowMs = 600`, the signal has to move at more than 90 units per second for long enough to cover 54 units.

## The same gesture seen by both

### A jab in the air

The acceleration of one axis goes up to 3 g and comes back through -1.5 g when the hand stops. With a threshold of 2 g, `Jab` reports one event with the direction +1, because the return swing belongs to the same burst. `Sweep` on the same signal reports two events, a sweep up followed 60 ms later by a sweep down. `Jab` fits this gesture.

### An arm that rises, then drops

The elevation of the arm goes from 0 to 90 degrees in 300 ms, stays there, and drops back to 0 in 300 ms. The sensor sends 12.5 readings per second, the threshold is 54 degrees, and both windows cover about 600 ms (8 samples for `Jab`).

| Time the arm stays up | `Sweep` | `Jab` |
|---|---|---|
| 0, 100 or 200 ms | up, then down | up only |
| 300, 400 or 600 ms | up, then down | up, then down |

`Jab` compares the whole range of its window. After the raise, that range stays above the threshold until the low readings have left the window, so a drop that comes earlier belongs to the first event. `Sweep` fits this gesture. A test in `tests/descriptors/sweep.cpp` covers the case of 200 ms.

## Which one to use

| Gesture | Use | Signal |
|---|---|---|
| Punch or jab in the air, flick of the wrist | `Jab`, `Jab2D`, `Jab3D` | Acceleration |
| Hit on a surface, drum stroke | `Impact` | Magnitude of the acceleration, piezo |
| Arm that drops or rises | `Sweep` | Elevation or tilt |
| Fader or ribbon thrown to one end | `Sweep` | Position |
| Quick step towards or away from a distance sensor | `Sweep` | Distance |
| Quick turn of the wrist or of the body | `Sweep` on an unwrapped angle, or `Spin` for the speed | Roll or azimuth, gyroscope |
| Device thrown or let go | `Freefall` | Acceleration |
| Continuous speed of a movement | `Derivative` | Position |

A `Sweep` with `watch = Down` on the elevation of the arm is the "drop" gesture of some pieces. `Freefall` detects a different event (the whole device is weightless), and it needs an accelerometer.

## Settings

```cpp
puara_gestures::Sweep drop;
drop.threshold = 54.0;      // degrees, the unit of the data
drop.windowMs = 600;        // the change may take up to 600 ms
drop.smoothMs = 120;        // time constant of the low-pass filter
drop.minInterval = 1500;    // one drop every 1.5 s at most
drop.watch = puara_gestures::Sweep::Down;

drop.update(elevation);     // or drop.update(elevation, timeMs)
if(drop.trigger)
  startSection();
```

- **`threshold`**: record the gesture, then record the movements that must not trigger it, and choose a value between the two sizes.
- **`windowMs`**: the longest time the gesture takes to cover `threshold`. A longer window accepts slower movements.
- **`smoothMs`**: keep it at 0 when the signal is clean. Noise adds to the change, and the filter removes it at the cost of a delay. The table below gives that delay for a drop of 90 degrees in 300 ms, read 100 times per second, with a threshold of 54 degrees and a window of 600 ms.
- **`minInterval`**: the time during which nothing can trigger after a sweep, in both directions. A movement that starts during that time is ignored, and it does not trigger late when the time is over.
- **`watch`**: `Both` (the default), `Up` or `Down`.

| `smoothMs` | Trigger after the start of the drop | Largest change measured |
|---|---|---|
| 0 | 190 ms | 90 degrees |
| 50 | 230 ms | 90 degrees |
| 120 | 290 ms | 88 degrees |
| 250 | 390 ms | 76 degrees |

## Limits

- An angle that jumps from 180 to -180 degrees counts as a sweep of 360 degrees. Pass the angle through `utils::Unwrap` first.
- A reading holds until the next one. When a sensor disconnects and comes back with a different value, the jump counts as a sweep.
- `Sweep` takes 920 bytes on a 64-bit computer. Most of it is the window, which keeps the extremes of 33 slices and has the same size at any sensor rate. `update()` does not allocate memory.
- When the time passed to `update(value, timeMs)` goes back (a score that loops), the window starts again at that reading.
