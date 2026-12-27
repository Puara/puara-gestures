/**
 * @file rotation.h
 * @brief Vector and quaternion helpers shared by the orientation filters and
 * the pointer classes.
 * @see https://github.com/Puara/puara-gestures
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
 * @brief Vector and quaternion helpers.
 *
 * @details Quaternions are Hamilton quaternions, and rotations follow the
 * right-hand rule. `rotate(multiply(a, b), v)` applies `b` first, then `a`.
 */
namespace rotation_math
{
constexpr double pi = 3.14159265358979323846;
/** @brief Radians in one degree. Multiply degrees by it, and divide radians by it. */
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
  double c = rotation_math::clamp(dot(a, b), -1.0, 1.0);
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

/**
 * @brief The smallest rotation that turns one unit vector onto another.
 *
 * Opposite vectors have no smallest rotation, and any perpendicular axis does.
 */
inline Quaternion rotationBetween(const Coord3D& from, const Coord3D& to)
{
  const Coord3D axis = cross(from, to);
  const double sine = norm(axis);
  const double cosine = dot(from, to);
  if(sine > 1e-9)
  {
    return axisAngle(scale(axis, 1.0 / sine), std::atan2(sine, cosine));
  }
  return cosine < 0.0 ? axisAngle(perpendicular(to), pi) : Quaternion{};
}

/**
 * @brief Orientation of a device, from two directions that it sees.
 *
 * The room has z up and x to the front.
 * @param up Direction of up, in device coordinates, different from (0, 0, 0).
 * @param front Direction of the front, in device coordinates. It may point up
 *        or down as well, because only its horizontal part counts. When it has
 *        none, `guess` gives the heading.
 * @param guess Orientation from which the device turns as little as possible to
 *        agree with `up`.
 */
inline Quaternion
orientationFrom(const Coord3D& up, const Coord3D& front, const Quaternion& guess = {})
{
  const Coord3D upNow = rotate(guess, normalize(up));
  const Quaternion level = multiply(rotationBetween(upNow, {0.0, 0.0, 1.0}), guess);

  const Coord3D frontNow = rotate(level, front);
  if(frontNow.x == 0.0 && frontNow.y == 0.0)
  {
    return level;
  }
  const double heading = std::atan2(frontNow.y, frontNow.x);
  return multiply(axisAngle({0.0, 0.0, 1.0}, -heading), level);
}

/**
 * @brief Interpolation between two orientations along the shorter arc.
 * @param a Unit quaternion at the start.
 * @param b Unit quaternion at the end.
 * @param t 0 returns `a`, 1 returns `b`, and the angle to `b` shrinks linearly.
 */
inline Quaternion slerp(const Quaternion& a, const Quaternion& b, double t)
{
  Quaternion turn = multiply(conjugate(a), b);
  if(turn.w < 0.0)
  {
    turn = {-turn.w, -turn.x, -turn.y, -turn.z};
  }
  const Coord3D halfSine{turn.x, turn.y, turn.z};
  const double angle = 2.0 * std::atan2(norm(halfSine), turn.w);
  return normalize(multiply(a, axisAngle(normalize(halfSine), t * angle)));
}

/**
 * @brief Turn `orientation` by a rotation rate held for `seconds`.
 * @param orientation Rotation from device to room coordinates.
 * @param rate Rotation rate about the device axes, in radians per second.
 * @param seconds Duration of the step.
 */
inline Quaternion
integrate(const Quaternion& orientation, const Coord3D& rate, double seconds)
{
  const double angle = norm(rate) * seconds;
  return normalize(multiply(orientation, axisAngle(normalize(rate), angle)));
}
}
}
