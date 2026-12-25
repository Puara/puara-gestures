/**
* @file pointer.h
* @brief Pointing direction from a device orientation, with in-use calibration,
* and its projection onto a sphere (dome) or a plane (screen).
* @see https://github.com/Puara/puara-gestures
* @see https://www.w3.org/TR/orientation-event/ (W3C DeviceOrientation angles)
* @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
* @author Edu Meneses (2026) - https://www.edumeneses.com
*/

#pragma once

#include <puara/structs.h>

#include <algorithm>
#include <cmath>

namespace puara_gestures
{

/**
 * @brief Small vector and quaternion helpers used by the pointer classes.
 *
 * @details All directions live in one room frame: x to the right (east), y to
 * the front (north) and z up. Azimuths are in degrees, clockwise seen from
 * above, 0 at the front (+y) and 90 on the right (+x), in (-180, 180].
 * Elevations are in degrees, 0 on the horizon and 90 at the zenith. This is
 * the compass and SpatGRIS convention. It differs from the ISO and Matlab
 * conventions of `spheric_to_cartesian()` and `phased_spheric_to_cartesian()`
 * in utils.h, which count azimuth counterclockwise from +x.
 *
 * Quaternions are Hamilton quaternions. `rotate(multiply(a, b), v)` applies
 * `b` first, then `a`.
 */
namespace pointer_math
{
constexpr double pi = 3.14159265358979323846;
constexpr double deg = pi / 180.0;

inline double clamp(double v, double lo, double hi)
{
  return std::max(lo, std::min(v, hi));
}

inline Coord3D add(const Coord3D& a, const Coord3D& b)
{
  return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Coord3D sub(const Coord3D& a, const Coord3D& b)
{
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Coord3D scale(const Coord3D& a, double s)
{
  return {a.x * s, a.y * s, a.z * s};
}

inline double dot(const Coord3D& a, const Coord3D& b)
{
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Coord3D cross(const Coord3D& a, const Coord3D& b)
{
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline double norm(const Coord3D& a)
{
  return std::sqrt(dot(a, a));
}

/** @brief Unit vector along `a` (returned unchanged when `a` has no length). */
inline Coord3D normalize(const Coord3D& a)
{
  double n = norm(a);
  return n > 0.0 ? scale(a, 1.0 / n) : a;
}

/** @brief Unit quaternion along `q` (identity when `q` has no length). */
inline Quaternion normalize(const Quaternion& q)
{
  double n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
  if(n <= 0.0)
  {
    return {};
  }
  return {q.w / n, q.x / n, q.y / n, q.z / n};
}

inline Quaternion multiply(const Quaternion& a, const Quaternion& b)
{
  return {
      a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
      a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
      a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
      a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

inline Quaternion conjugate(const Quaternion& q)
{
  return {q.w, -q.x, -q.y, -q.z};
}

/** @brief Rotation by `radians` about `unitAxis` (right-hand rule). */
inline Quaternion axisAngle(const Coord3D& unitAxis, double radians)
{
  double s = std::sin(0.5 * radians);
  return {std::cos(0.5 * radians), unitAxis.x * s, unitAxis.y * s, unitAxis.z * s};
}

/** @brief Rotate `v` by the unit quaternion `q`. */
inline Coord3D rotate(const Quaternion& q, const Coord3D& v)
{
  Coord3D u{q.x, q.y, q.z};
  Coord3D t = scale(cross(u, v), 2.0);
  return add(add(v, scale(t, q.w)), cross(u, t));
}

/** @brief Unit vector for an azimuth and an elevation, in degrees. */
inline Coord3D direction(double azimuthDeg, double elevationDeg)
{
  double a = azimuthDeg * deg;
  double e = elevationDeg * deg;
  return {std::cos(e) * std::sin(a), std::cos(e) * std::cos(a), std::sin(e)};
}

/** @brief Azimuth and elevation of `d`, in degrees. */
inline void azimuthElevation(const Coord3D& d, double& azimuthDeg, double& elevationDeg)
{
  Coord3D u = normalize(d);
  azimuthDeg = std::atan2(u.x, u.y) / deg;
  elevationDeg = std::asin(pointer_math::clamp(u.z, -1.0, 1.0)) / deg;
}

/** @brief A unit vector perpendicular to the unit vector `d`. */
inline Coord3D perpendicular(const Coord3D& d)
{
  Coord3D other = std::fabs(d.z) < 0.9 ? Coord3D{0.0, 0.0, 1.0} : Coord3D{1.0, 0.0, 0.0};
  return normalize(cross(d, other));
}

/**
 * @brief Spherical interpolation between two unit vectors.
 * @param a Unit vector at the start.
 * @param b Unit vector at the end.
 * @param t 0 returns `a`, 1 returns `b`, and the angle to `b` shrinks linearly.
 */
inline Coord3D slerp(const Coord3D& a, const Coord3D& b, double t)
{
  double c = pointer_math::clamp(dot(a, b), -1.0, 1.0);
  if(c > 0.9995)
  {
    return normalize(add(a, scale(sub(b, a), t)));
  }
  double theta = std::acos(c);
  if(c < -0.9995)
  {
    // Turn about the normal of both vectors (any perpendicular axis when
    // they are exactly opposite), which keeps the path on their great circle.
    Coord3D normal = cross(a, b);
    double length = norm(normal);
    Coord3D axis = length > 1e-9 ? scale(normal, 1.0 / length) : perpendicular(a);
    return rotate(axisAngle(axis, t * theta), a);
  }
  double s = std::sin(theta);
  return normalize(add(
      scale(a, std::sin((1.0 - t) * theta) / s), scale(b, std::sin(t * theta) / s)));
}

/** @brief Turn that adds `degrees` to every azimuth (clockwise seen from above). */
inline Quaternion yawRotation(double degrees)
{
  return axisAngle({0.0, 0.0, -1.0}, degrees * deg);
}

/**
 * @brief Device orientation from the W3C DeviceOrientation angles.
 *
 * @details The browser's `deviceorientation` event gives alpha, beta and gamma
 * in degrees, intrinsic Z-X'-Y'' angles of the device frame (x to the right of
 * the screen, y to its top edge, z out of the screen) in an earth frame with
 * x east, y north and z up. The result rotates device coordinates into that
 * earth frame, which is the room frame of these helpers.
 *
 * On iOS, and in Chrome's plain `deviceorientation` event, alpha is relative
 * to an arbitrary start heading. Calibrate with `Pointer::center()` or
 * `Pointer::alignTo()`.
 */
inline Quaternion fromW3C(double alphaDeg, double betaDeg, double gammaDeg)
{
  Quaternion qz = axisAngle({0.0, 0.0, 1.0}, alphaDeg * deg);
  Quaternion qx = axisAngle({1.0, 0.0, 0.0}, betaDeg * deg);
  Quaternion qy = axisAngle({0.0, 1.0, 0.0}, gammaDeg * deg);
  return multiply(qz, multiply(qx, qy));
}
}

/**
 * @class Pointer
 * @brief Where a handheld device points, calibrated in use.
 *
 * @details `Pointer` turns a device orientation (a quaternion, or the W3C
 * DeviceOrientation angles of a phone browser) into a unit direction in the
 * room frame described in @ref pointer_math. Only the device axis named in
 * `axis` counts, so rotating the device about that axis (roll) leaves the
 * output unchanged.
 *
 * Orientation sensors without a magnetometer, or used in rooms where the
 * magnetometer is unreliable (metal structures, speakers), give a heading
 * that starts anywhere and drifts. The calibration is a rotation applied
 * after the sensor, and three gestures set it:
 * @li `center(azimuth)` turns the current heading to a known azimuth (for
 * example the screen or the stage) and removes any tilt correction.
 * @li `beginAlign()` and `endAlign()` implement a "hold, point at the cursor,
 * let go" gesture. The output freezes while the user holds, the user points
 * the device at the frozen cursor, and the release rotates the calibration
 * so that the device lands on the cursor. This removes drift and sensor
 * tilt bias.
 * @li `alignTo(target)` does the same at once for a known target direction.
 *
 * An alignment turns about the vertical first, which keeps a level sweep
 * level, and tilts in the target's vertical plane for the rest. Near the
 * zenith the azimuth means little, so the turn fades out between
 * `alignFadeStart` and `alignFadeEnd` degrees of elevation and the tilt
 * takes over.
 *
 * The direction starts at the device, so it is the direction from the
 * user's position. @ref PointerSphere and @ref PointerPlane intersect it
 * with a dome or a screen.
 *
 * Example with a phone browser's angles sent over the network:
 * @code
 * #include <puara/descriptors/pointer.h>
 *
 * puara_gestures::Pointer pointer;
 * pointer.smoothing = 0.05; // seconds
 *
 * void onOrientation(double alpha, double beta, double gamma, double dt) {
 *   pointer.updateW3C(alpha, beta, gamma, dt);
 *   double az = pointer.azimuth;   // degrees, clockwise from the front
 *   double el = pointer.elevation; // degrees above the horizon
 * }
 * void onCenterButton() { pointer.center(0.0); } // facing the front now
 * void onAlignPressed() { pointer.beginAlign(); }
 * void onAlignReleased() { pointer.endAlign(); }
 * @endcode
 *
 * Header-only, doubles only, no allocation. The guide in docs/pointer.md
 * explains the frames, the calibration and the parallax correction in more
 * detail.
 *
 * @ingroup puara_gestures_descriptors
 */
class Pointer
{
public:
  Pointer() noexcept = default;

  // --- Configuration -------------------------------------------------------

  /**
   * @brief Device axis that points, in the device frame.
   *
   * The default (0, 1, 0) is the top edge of a phone in the W3C device frame.
   * Use (0, 0, -1) to point with the back camera of a phone.
   */
  Coord3D axis{0.0, 1.0, 0.0};

  /**
   * @brief Smoothing time constant in seconds (0 turns it off).
   *
   * The output moves toward the new direction along the sphere and covers
   * 63 % of the angle in this time. It needs `dt` in `update()`. The first
   * update goes to its direction at once.
   */
  double smoothing = 0.0;

  /** @brief Elevation (degrees) where alignments start to fade out their turn. */
  double alignFadeStart = 60.0;
  /** @brief Elevation (degrees) above which alignments only tilt. */
  double alignFadeEnd = 80.0;

  // --- Outputs -------------------------------------------------------------

  /** @brief Calibrated pointing direction, unit vector in the room frame. */
  Coord3D direction{0.0, 1.0, 0.0};
  /** @brief Azimuth of `direction` in degrees, clockwise from the front, (-180, 180]. */
  double azimuth = 0.0;
  /** @brief Elevation of `direction` in degrees, [-90, 90]. */
  double elevation = 0.0;
  /** @brief Pointing direction before calibration. */
  Coord3D rawDirection{0.0, 1.0, 0.0};
  /** @brief True between `beginAlign()` and `endAlign()`, while the output is frozen. */
  bool aligning = false;

  // --- Input ---------------------------------------------------------------

  /**
   * @brief Update from a device orientation.
   * @param orientation Rotation from device coordinates to room coordinates.
   * @param dt Seconds since the previous update, used by `smoothing`.
   * @return The calibrated direction.
   */
  Coord3D update(const Quaternion& orientation, double dt = 0.0)
  {
    rawDirection = pointer_math::normalize(pointer_math::rotate(
        pointer_math::normalize(orientation), pointer_math::normalize(axis)));
    if(!aligning)
    {
      Coord3D target = pointer_math::rotate(m_calibration, rawDirection);
      if(m_hasDirection && smoothing > 0.0 && dt > 0.0)
      {
        direction = pointer_math::slerp(direction, target, 1.0 - std::exp(-dt / smoothing));
      }
      else
      {
        direction = target;
      }
      m_hasDirection = true;
      refreshAngles();
    }
    return direction;
  }

  /**
   * @brief Update from the W3C DeviceOrientation angles of a phone browser.
   * @see pointer_math::fromW3C()
   */
  Coord3D updateW3C(double alphaDeg, double betaDeg, double gammaDeg, double dt = 0.0)
  {
    return update(pointer_math::fromW3C(alphaDeg, betaDeg, gammaDeg), dt);
  }

  /** @brief The calibrated direction. */
  Coord3D current_value() const { return direction; }

  // --- Calibration ---------------------------------------------------------

  /**
   * @brief Declare that the device now points at `azimuthDeg`.
   *
   * Sets the calibration to a pure turn about the vertical and drops any
   * tilt an alignment added. The elevation stays as the sensor gives it.
   */
  void center(double azimuthDeg)
  {
    double rawAzimuth = 0.0, rawElevation = 0.0;
    pointer_math::azimuthElevation(rawDirection, rawAzimuth, rawElevation);
    m_calibration = pointer_math::yawRotation(azimuthDeg - rawAzimuth);
    aligning = false;
    snap();
  }

  /**
   * @brief Declare that the device now points at `target` (room frame).
   *
   * Rotates the calibration so that the output becomes `target` exactly.
   */
  void alignTo(const Coord3D& target)
  {
    Coord3D t = pointer_math::normalize(target);
    m_calibration = realign(m_calibration, rawDirection, t);
    aligning = false;
    direction = t;
    refreshAngles();
  }

  /** @brief Freeze the output (the cursor) until `endAlign()` or `cancelAlign()`. */
  void beginAlign() { aligning = true; }

  /** @brief Align the device onto the frozen output and release it. */
  void endAlign()
  {
    if(aligning)
    {
      alignTo(direction);
    }
  }

  /** @brief Release the frozen output without changing the calibration. */
  void cancelAlign()
  {
    aligning = false;
    snap();
  }

  /** @brief Current calibration, rotation from raw to calibrated directions. */
  const Quaternion& calibration() const { return m_calibration; }

  /** @brief Restore a calibration saved from `calibration()`. */
  void setCalibration(const Quaternion& calibration)
  {
    m_calibration = pointer_math::normalize(calibration);
    snap();
  }

  /** @brief Drop the calibration (raw and calibrated directions become equal). */
  void resetCalibration() { setCalibration({}); }

  /** @brief Drop the calibration and the last orientation. */
  void reset()
  {
    m_calibration = {};
    aligning = false;
    rawDirection = pointer_math::normalize(axis);
    snap();
    m_hasDirection = false;
  }

private:
  Quaternion m_calibration{};
  /** False until the first update, which has no earlier direction to glide from. */
  bool m_hasDirection = false;

  void refreshAngles() { pointer_math::azimuthElevation(direction, azimuth, elevation); }

  void snap()
  {
    if(!aligning)
    {
      direction = pointer_math::rotate(m_calibration, rawDirection);
      refreshAngles();
    }
  }

  Quaternion
  realign(const Quaternion& calibration, const Coord3D& raw, const Coord3D& target) const
  {
    using namespace pointer_math;
    Coord3D now = rotate(calibration, raw);
    double azNow = 0.0, elNow = 0.0, azTarget = 0.0, elTarget = 0.0;
    azimuthElevation(now, azNow, elNow);
    azimuthElevation(target, azTarget, elTarget);
    double high = std::max(elNow, elTarget);
    double span = alignFadeEnd - alignFadeStart;
    double weight = span > 0.0 ? pointer_math::clamp((alignFadeEnd - high) / span, 0.0, 1.0)
                               : (high < alignFadeEnd ? 1.0 : 0.0);
    Quaternion turn = yawRotation(std::remainder(azTarget - azNow, 360.0) * weight);
    Coord3D turned = rotate(turn, now);
    Coord3D tiltAxis = cross(turned, target);
    double s = norm(tiltAxis);
    double c = dot(turned, target);
    Quaternion tilt{};
    if(s > 1e-9)
    {
      tilt = axisAngle(scale(tiltAxis, 1.0 / s), std::atan2(s, c));
    }
    else if(c < 0.0)
    {
      tilt = axisAngle(perpendicular(target), pi);
    }
    return normalize(multiply(tilt, multiply(turn, calibration)));
  }
};

/**
 * @class PointerSphere
 * @brief Where a pointing direction meets a sphere, such as a dome.
 *
 * @details The sphere has its centre at the origin of the room frame. `eye` is
 * the user's position relative to that centre, in the unit of `radius`. The
 * ray from `eye` along the direction meets the sphere at `point`, and
 * `azimuth` and `elevation` give that point seen from the centre, which is
 * the dome's own coordinate system (the one a domemaster image uses).
 *
 * With `eye` at the centre the output angles equal the input ones. With the
 * user at distance d from the centre, a direction at angle theta from the
 * user's offset lands asin(d sin(theta) / radius) away from where a centred
 * user would point. A rotation cannot remove this error, since it changes
 * with the direction. Set `eye` to the user's seat to remove it. To
 * calibrate on a known dome point with an off-centre eye, call
 * `pointer.alignTo(sphere.directionTo(azimuth, elevation))`.
 *
 * Projections of the hit point:
 * @li `fisheye`, an equidistant fisheye (domemaster) of `fov` degrees of
 * aperture. The zenith is at the centre, the front at the bottom edge, the
 * right on the right edge, in [-1, 1] with y up. The aperture is 180 for a
 * hemisphere, more for domes whose image reaches below the horizon.
 * @li `equirect`, an equirectangular map in [-1, 1]: x = azimuth / 180,
 * y = elevation / 90.
 *
 * Example:
 * @code
 * puara_gestures::PointerSphere dome;
 * dome.radius = 9.0;            // metres
 * dome.eye = {0.0, -3.0, -1.0}; // seat 3 m behind the centre, 1 m lower
 * dome.fov = 210.0;
 * if (dome.update(pointer.direction)) {
 *   drawCursor(dome.fisheye.x, dome.fisheye.y);
 * }
 * @endcode
 *
 * @ingroup puara_gestures_descriptors
 */
class PointerSphere
{
public:
  // --- Configuration -------------------------------------------------------

  /** @brief Sphere radius, in any unit shared with `eye`. */
  double radius = 1.0;
  /** @brief User position relative to the sphere centre. */
  Coord3D eye{0.0, 0.0, 0.0};
  /** @brief Full aperture of the fisheye projection, in degrees. */
  double fov = 180.0;

  // --- Outputs -------------------------------------------------------------

  /** @brief True when the last direction met the sphere. */
  bool hit = false;
  /** @brief Hit point, relative to the sphere centre. */
  Coord3D point{0.0, 1.0, 0.0};
  /** @brief Azimuth of the hit point seen from the centre, degrees. */
  double azimuth = 0.0;
  /** @brief Elevation of the hit point seen from the centre, degrees. */
  double elevation = 0.0;
  /** @brief Hit point on the fisheye (domemaster) image, [-1, 1], y up. */
  Coord2D fisheye{0.0, -1.0};
  /** @brief Hit point on the equirectangular map, [-1, 1]. */
  Coord2D equirect{0.0, 0.0};

  /**
   * @brief Intersect a pointing direction with the sphere.
   * @param direction Room-frame direction from `eye`, for example `Pointer::direction`.
   * @return True when the ray meets the sphere. The outputs keep their last
   * values otherwise.
   */
  bool update(const Coord3D& direction)
  {
    using namespace pointer_math;
    Coord3D d = normalize(direction);
    double b = dot(eye, d);
    double c = dot(eye, eye) - radius * radius;
    double disc = b * b - c;
    if(disc < 0.0)
    {
      hit = false;
      return false;
    }
    double root = std::sqrt(disc);
    double t = c <= 0.0 ? -b + root : -b - root;
    if(t < 0.0)
    {
      hit = false;
      return false;
    }
    point = add(eye, scale(d, t));
    azimuthElevation(point, azimuth, elevation);
    fisheye = toFisheye(azimuth, elevation, fov);
    equirect = toEquirect(azimuth, elevation);
    hit = true;
    return true;
  }

  /** @brief Direction from `eye` to the sphere point at this azimuth and elevation. */
  Coord3D directionTo(double azimuthDeg, double elevationDeg) const
  {
    using namespace pointer_math;
    Coord3D p = scale(pointer_math::direction(azimuthDeg, elevationDeg), radius);
    return normalize(sub(p, eye));
  }

  /** @brief Equidistant fisheye position of an azimuth and elevation. */
  static Coord2D toFisheye(double azimuthDeg, double elevationDeg, double fovDeg)
  {
    double r = (90.0 - elevationDeg) / (0.5 * fovDeg);
    double a = azimuthDeg * pointer_math::deg;
    return {r * std::sin(a), -r * std::cos(a)};
  }

  /** @brief Azimuth and elevation of an equidistant fisheye position. */
  static void
  fromFisheye(const Coord2D& p, double fovDeg, double& azimuthDeg, double& elevationDeg)
  {
    double r = std::sqrt(p.x * p.x + p.y * p.y);
    elevationDeg = 90.0 - r * 0.5 * fovDeg;
    azimuthDeg = r > 1e-12 ? std::atan2(p.x, -p.y) / pointer_math::deg : 0.0;
  }

  /** @brief Equirectangular position of an azimuth and elevation. */
  static Coord2D toEquirect(double azimuthDeg, double elevationDeg)
  {
    return {azimuthDeg / 180.0, elevationDeg / 90.0};
  }
};

/**
 * @class PointerPlane
 * @brief Where a pointing direction meets a flat rectangle, such as a screen.
 *
 * @details The screen is a rectangle of `width` by `height` centred on
 * `center`, with `right` and `up` as its unit edge directions (they must be
 * perpendicular). Its front faces the user. `eye` is the user's position.
 * All positions share one unit in the room frame described in
 * @ref pointer_math.
 *
 * `position` is the hit point across the screen in [-1, 1], x to the right
 * and y up, and it keeps counting past the edges so a cursor can stop at
 * the border. `inside` tells whether the point is on the screen.
 *
 * Example (a 1.6 m by 0.9 m screen, 2 m in front of the user):
 * @code
 * puara_gestures::PointerPlane screen;
 * screen.center = {0.0, 2.0, 0.0};
 * screen.width = 1.6;
 * screen.height = 0.9;
 * if (screen.update(pointer.direction) && screen.inside) {
 *   int px = int((screen.position.x + 1.0) * 0.5 * 1920);
 *   int py = int((1.0 - screen.position.y) * 0.5 * 1080);
 * }
 * @endcode
 *
 * @ingroup puara_gestures_descriptors
 */
class PointerPlane
{
public:
  // --- Configuration -------------------------------------------------------

  /** @brief Centre of the rectangle. */
  Coord3D center{0.0, 2.0, 0.0};
  /** @brief Unit direction of the rectangle's width, toward its right edge. */
  Coord3D right{1.0, 0.0, 0.0};
  /** @brief Unit direction of the rectangle's height, toward its top edge. */
  Coord3D up{0.0, 0.0, 1.0};
  /** @brief Rectangle width. */
  double width = 1.6;
  /** @brief Rectangle height. */
  double height = 0.9;
  /** @brief User position. */
  Coord3D eye{0.0, 0.0, 0.0};

  // --- Outputs -------------------------------------------------------------

  /** @brief True when the last direction met the plane in front of the user. */
  bool hit = false;
  /** @brief True when the hit point lies on the rectangle. */
  bool inside = false;
  /** @brief Hit point in the room frame. */
  Coord3D point{0.0, 2.0, 0.0};
  /** @brief Hit point across the rectangle, [-1, 1] on it, x right, y up. */
  Coord2D position{0.0, 0.0};

  /**
   * @brief Intersect a pointing direction with the plane.
   * @param direction Room-frame direction from `eye`, for example `Pointer::direction`.
   * @return True when the ray meets the plane in front of the user. The
   * outputs keep their last values otherwise, and `inside` is false.
   */
  bool update(const Coord3D& direction)
  {
    using namespace pointer_math;
    Coord3D d = normalize(direction);
    Coord3D r = normalize(right);
    Coord3D u = normalize(up);
    Coord3D n = cross(r, u);
    double facing = dot(d, n);
    hit = false;
    inside = false;
    if(std::fabs(facing) < 1e-9)
    {
      return false;
    }
    double t = dot(sub(center, eye), n) / facing;
    if(t <= 0.0)
    {
      return false;
    }
    point = add(eye, scale(d, t));
    Coord3D local = sub(point, center);
    position = {dot(local, r) / (0.5 * width), dot(local, u) / (0.5 * height)};
    hit = true;
    inside = std::fabs(position.x) <= 1.0 && std::fabs(position.y) <= 1.0;
    return true;
  }

  /** @brief Direction from `eye` to a position on the rectangle, [-1, 1]. */
  Coord3D directionTo(double x, double y) const
  {
    using namespace pointer_math;
    Coord3D p = add(
        center,
        add(scale(normalize(right), x * 0.5 * width),
            scale(normalize(up), y * 0.5 * height)));
    return normalize(sub(p, eye));
  }
};
}
