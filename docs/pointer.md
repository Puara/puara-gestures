# Pointing at a dome or a screen

This guide explains the three classes in `include/puara/descriptors/pointer.h`. `Pointer` turns the orientation of a handheld device (a phone, a T-Stick, any IMU with sensor fusion) into a calibrated pointing direction. `PointerSphere` and `PointerPlane` find where that direction lands on a dome or on a flat screen, as 2D coordinates a renderer can use to draw a cursor. The header documents every member and parameter, and the same reference is on the [Doxygen site](https://puara.github.io/puara-gestures/).

## Pipeline

```
device orientation         Pointer                       PointerSphere or PointerPlane
(W3C angles or       --->  raw direction           --->  ray from the user's seat
 a quaternion)             calibration rotation          hit point on the dome or screen
                           smoothing                     fisheye, equirect or screen x/y
                           direction, azimuth,
                           elevation
```

An orientation has three degrees of freedom and a pointing direction has two (an azimuth and an elevation). `Pointer` keeps the device axis that points and drops the roll about that axis, so twisting the device does not move the cursor. The flat 2D projection comes last, in `PointerSphere` or `PointerPlane`, because it depends on the surface and on where the user stands.

## Frames and conventions

All directions share one room frame:

| Axis | Points to |
|---|---|
| x | the right (east) |
| y | the front (north) |
| z | up |

The angles follow the compass and SpatGRIS conventions:

- Azimuth in degrees, clockwise seen from above, 0 at the front (+y) and 90 on the right (+x), in (-180, 180].
- Elevation in degrees, 0 on the horizon and 90 at the zenith.
- Quaternions in the Hamilton convention (`{w, x, y, z}`). An orientation quaternion rotates device coordinates into room coordinates.

The `spheric_to_cartesian()` helpers in `utils.h` count azimuth counterclockwise from +x (the ISO and Matlab conventions), so convert explicitly when an application uses both. The `pointer_math` namespace holds the helpers that implement the conventions of this guide (`direction()`, `azimuthElevation()`, `rotate()`, `slerp()`, `fromW3C()` and a few vector operations). They are public, and an application can use them for its own geometry.

## Feeding the orientation

### From a phone browser

A web page receives the `deviceorientation` event with `alpha`, `beta` and `gamma` in degrees (the W3C DeviceOrientation angles, intrinsic Z-X'-Y'' rotations). The phone's operating system has already fused its gyroscope, accelerometer and magnetometer, which gives a stable orientation without any filter on our side. Send the three angles to the application (over OSC or a WebSocket, for example) and call:

```cpp
pointer.updateW3C(alpha, beta, gamma, dt);
```

`pointer_math::fromW3C()` builds the quaternion `qz(alpha) * qx(beta) * qy(gamma)`. In the W3C device frame, x points to the right of the screen, y to its top edge and z out of the screen. The default `axis` (0, 1, 0) is the top edge, so the user points with the phone like a remote control. Set `pointer.axis = {0.0, 0.0, -1.0}` to point with the back camera.

On iOS, and in Chrome's `deviceorientation` event, alpha starts at an arbitrary heading. Chrome's `deviceorientationabsolute` event and the iOS `webkitCompassHeading` property use the compass, which metal structures and loudspeakers disturb. The classes work with a relative heading and rely on the calibration (see the Calibration section). Beta and gamma come from gravity and are absolute.

Browsers only give motion data to pages served over HTTPS, and iOS also asks the user for permission (`DeviceOrientationEvent.requestPermission()`, called from a tap).

### From a sensor fusion filter

`pointer.update(quaternion, dt)` takes any orientation quaternion that rotates device coordinates into a room whose z axis points up. The Madgwick, Mahony and Kalman filters of the library give such a quaternion:

```cpp
puara_gestures::MahonyQuaternionFilter filter(1.0, 0.1);
puara_gestures::Pointer pointer;

void setup()
{
  filter.startFrom(readImu()); // with the device at rest
}

void loop()
{
  if(filter.update(readImu(), true)) // gyroscope in degrees per second
    pointer.update(filter.getQuaternion());
}
```

The filters put the magnetic north on the x axis of the room, so a device that points north gives the azimuth 90 until the first `center()`. Without a magnetometer, the azimuth starts anywhere and drifts, and the calibration also corrects that. The elevation comes from gravity in both cases.

The accelerometer, the gyroscope and the magnetometer have to use the same right-handed axes (see `OrientationFilter` in `include/puara/utils/orientationFilter.h`). We tested the filters with `Pointer` on simulated readings, and not yet on an instrument. Check these points on your device:

1. Call `pointer.resetCalibration()`.
2. Point the device's `axis` to the front, turn it by a quarter turn to the right, and point it straight up.
3. Read `pointer.azimuth` and `pointer.elevation` each time. The azimuth should grow by 90 between the first two, and the elevation should be close to 0, 0 and 90.

If the sensor is mounted at an angle in the instrument, hold the instrument level and call `filter.tare()` once. The calibration below cannot replace it, because it turns the room (see [What a calibration can fix](#what-a-calibration-can-fix)).

If the azimuth decreases, or if the elevation moves the wrong way, one of the sensors uses other axes. For a filter that returns the rotation from room to device coordinates, pass `pointer_math::conjugate(q)`.

## Calibration

The calibration is one rotation applied after the sensor (`direction = calibration * rawDirection`). It starts as the identity, and three gestures set it.

### center(azimuth)

The user points at a known place (the front of the room, the stage, the centre of a screen) and presses a button. `pointer.center(0.0)` turns the heading so that the current direction gets azimuth 0, or any other azimuth the place has. The calibration becomes a pure turn about the vertical. Any tilt an earlier alignment added is dropped, and the elevation stays as the sensor measures it. Use it at the start of a session and whenever the user wants a clean start.

### beginAlign() and endAlign()

This pair implements a "hold, point at the cursor, let go" gesture. It corrects drift and tilt bias wherever the user looks, with no reference point in the room:

1. The user presses and holds a button, and the application calls `beginAlign()`. The output (the cursor) freezes and `aligning` becomes true. `rawDirection` keeps following the device.
2. The user points the device at the frozen cursor.
3. The user releases the button, and the application calls `endAlign()`. The calibration rotates so that the device's current direction lands exactly on the cursor, and the cursor follows the device again.

`cancelAlign()` releases the cursor and keeps the calibration as it was.

### alignTo(target)

`alignTo(target)` aligns at once on a known room direction, for example a marker the application asks the user to point at. With `PointerSphere`, pass the direction from the user's seat (`pointer.alignTo(dome.directionTo(azimuth, elevation))`).

### How an alignment rotates

The shortest rotation from the current direction to the target has an oblique axis, so it tilts the whole room when the heading error is large. After such a correction, a level sweep of the device draws a slanted path. `Pointer` splits the correction in two:

1. A turn about the vertical axis matches the azimuths. It corrects the heading error (large, since the heading drifts) and keeps level sweeps level.
2. A tilt in the vertical plane of the target matches the elevations. It corrects the elevation error, which is small because the elevation comes from gravity.

All azimuths meet at the zenith, so near it a heading difference says little about the error. The turn fades out between `alignFadeStart` (60 degrees by default) and `alignFadeEnd` (80 degrees) of elevation, measured on the higher of the two directions, and the tilt takes over. Above `alignFadeEnd` an alignment is the shortest rotation.

### Saving a calibration

`calibration()` returns the rotation as a quaternion and `setCalibration(q)` restores it, per seat or per session. A saved calibration stays valid while the sensor keeps its heading reference, and a browser reload restarts the relative heading of a phone. `resetCalibration()` returns to the raw sensor directions, and `reset()` also forgets the last orientation.

### What a calibration can fix

A calibration is one rotation for the whole room. It removes the heading offset and the drift of the sensor everywhere, and any other error around the direction of the alignment. Errors that change with the direction come back elsewhere:

- A sensor mounted at an angle. After an alignment to the front, a sensor mounted 10 degrees too high reads 20 degrees too high behind the user. `tare()` of the orientation filters removes this error in every direction.
- The parallax of a user who sits away from the centre of a dome (see the Parallax section).

## Smoothing

`smoothing` is a time constant in seconds, and 0 (the default) turns it off. Each update moves the output along the sphere toward the new direction and covers 63 % of the remaining angle in one time constant, whatever the update rate. Pass `dt` (seconds since the previous update) to `update()` or `updateW3C()`, otherwise the output follows the sensor without smoothing. A value around 0.05 s is a reasonable start for a phone held in the hand. The output stays frozen during an alignment.

## Landing on a dome: PointerSphere

`PointerSphere` puts the centre of the dome at the origin of the room frame. Set `radius` and the user's position `eye` relative to the centre (in one unit, metres for example), then call `update(pointer.direction)`. The ray from `eye` meets the sphere at `point`, and `azimuth` and `elevation` give that point seen from the centre, which is how the dome's projection addresses it.

```cpp
puara_gestures::PointerSphere dome;
dome.radius = 9.0;            // an 18 m dome
dome.eye = {0.0, -3.0, -1.0}; // seat 3 m behind the centre, hand 1 m below it
dome.fov = 210.0;
if (dome.update(pointer.direction)) {
    drawCursor(dome.fisheye.x, dome.fisheye.y);
}
```

`PointerSphere` treats the dome as a full sphere. A ray toward the floor returns a negative elevation, and the application decides what to do with it (clamp the cursor to the lowest visible elevation, for example). With `eye` outside the sphere (a globe or a model in front of the user), `update()` returns the near side and returns false when the ray misses. The outputs keep their last values after a miss.

### Parallax

A user at the centre of the dome sees the dome's azimuth and elevation as their own pointing angles. A user at distance d from the centre who points at an angle theta from their offset lands `asin(d · sin(theta) / R)` away from the point a centred user would reach. The error peaks at `asin(d / R)` when the user points across the offset:

| Seat distance d (R = 9 m) | Largest error |
|---|---|
| 1 m | 6.4° |
| 3 m | 19.5° |
| 5 m | 33.7° |

The error changes with the direction, so no rotation removes it. An alignment cancels it at the aligned point and leaves it everywhere else. Setting `eye` to the user's seat removes it, because the intersection follows the real ray from the seat. To align on a dome point from an off-centre seat, pass `dome.directionTo(azimuth, elevation)` to `pointer.alignTo()`.

### 2D outputs

`PointerSphere` gives two image positions of the hit point, both in [-1, 1] with y up:

- `fisheye`, the equidistant fisheye (domemaster) position. The zenith is at the centre, the front at the bottom edge and the right on the right edge. The distance from the centre is (90 - elevation) / (fov / 2), where `fov` is the full aperture of the image (180 for a hemisphere, 210 for an image that reaches 15 degrees below the horizon).
- `equirect`, the equirectangular position, with x = azimuth / 180 and y = elevation / 90.

For an image of W by H pixels, the pixel is `((x + 1) / 2 * W, (1 - y) / 2 * H)`. The static helpers `toFisheye()`, `fromFisheye()` and `toEquirect()` convert angles without a ray, to place targets on the image or to read a mouse click on a domemaster preview.

## Landing on a screen: PointerPlane

`PointerPlane` describes a rectangle by its `center`, two perpendicular unit vectors along its width (`right`) and height (`up`), its `width` and its `height`. `eye` is the user's position, in the same unit. After `update(pointer.direction)`:

- `hit` tells whether the ray meets the plane in front of the user.
- `point` is the hit point in the room frame.
- `position` is the hit point across the rectangle, in [-1, 1] on it, x to the right and y up. It keeps counting past the edges, so a cursor can stop at the border with a clamp.
- `inside` tells whether the hit point lies on the rectangle.

A screen on the right wall, seen by a user who turns to face it, has its right edge toward the back of the room:

```cpp
puara_gestures::PointerPlane wall;
wall.center = {3.0, 0.0, 1.0};  // 3 m to the right, 1 m above the hand
wall.right = {0.0, -1.0, 0.0};
wall.up = {0.0, 0.0, 1.0};
wall.width = 3.2;
wall.height = 1.8;
```

`directionTo(x, y)` returns the direction from `eye` to a position on the rectangle, for `pointer.alignTo()`. For several screens, use one `PointerPlane` per screen and test `inside` on each.

## Example and tests

`examples/arduino/descriptors/pointer/pointer.ino` shows the loop on a microcontroller. It reads a quaternion from a placeholder `readOrientation()`, handles a CENTER button and an ALIGN button with edge detection, and prints the dome position on the serial port. `examples/arduino/descriptors/pointerPlane/pointerPlane.ino` moves a cursor on a flat screen with a simulated orientation.

`tests/descriptors/pointer.cpp` covers the W3C conversion, the roll invariance, the three calibration gestures, the smoothing, the parallax formula and the round trips on both surfaces. Run it with the other host tests (see `tests/README.md`).

## Limits

- `Pointer` ignores the roll about the pointing axis. An application that wants twist as a control reads it from the full quaternion.
- The frame convention of the library's fusion filters is unverified with `Pointer` (see the section on sensor fusion filters).
- `PointerSphere` and `PointerPlane` need the user's position. With an audience, measure the seats, or accept the parallax error and align near the area where the game or the piece happens.
