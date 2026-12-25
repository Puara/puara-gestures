#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <cmath>
#include <random>

using namespace puara_gestures;
using namespace puara_gestures::pointer_math;

namespace
{
double angleBetween(const Coord3D& a, const Coord3D& b)
{
  Coord3D u = normalize(a), v = normalize(b);
  return std::atan2(norm(cross(u, v)), dot(u, v)) / deg;
}

void checkDirection(const Coord3D& actual, const Coord3D& expected, double marginDeg = 1e-6)
{
  CHECK(angleBetween(actual, expected) == Catch::Approx(0.0).margin(marginDeg));
}

Quaternion randomOrientation(std::mt19937& rng)
{
  std::uniform_real_distribution<double> a(-180.0, 180.0);
  std::uniform_real_distribution<double> b(-90.0, 90.0);
  return fromW3C(a(rng), a(rng), b(rng));
}
}

TEST_CASE("Pointer reads W3C DeviceOrientation angles", "[descriptors][pointer]")
{
  Pointer pointer;

  // Phone flat, top edge to the front.
  pointer.updateW3C(0.0, 0.0, 0.0);
  checkDirection(pointer.direction, {0.0, 1.0, 0.0});
  CHECK(pointer.azimuth == Catch::Approx(0.0).margin(1e-9));
  CHECK(pointer.elevation == Catch::Approx(0.0).margin(1e-9));

  // Alpha grows counterclockwise, so a quarter turn left is azimuth -90.
  pointer.updateW3C(90.0, 0.0, 0.0);
  CHECK(pointer.azimuth == Catch::Approx(-90.0));
  CHECK(pointer.elevation == Catch::Approx(0.0).margin(1e-9));

  // Beta raises the top edge.
  pointer.updateW3C(0.0, 90.0, 0.0);
  CHECK(pointer.elevation == Catch::Approx(90.0));

  pointer.updateW3C(-45.0, 30.0, 0.0);
  CHECK(pointer.azimuth == Catch::Approx(45.0));
  CHECK(pointer.elevation == Catch::Approx(30.0));
}

TEST_CASE("Pointer ignores roll about the pointing axis", "[descriptors][pointer]")
{
  // The top edge in the earth frame is Rz(alpha) Rx(beta) (0, 1, 0), whatever
  // gamma is. This is the closed form the constellation surface of
  // puara-server uses.
  std::mt19937 rng(7);
  std::uniform_real_distribution<double> a(-180.0, 180.0);
  std::uniform_real_distribution<double> g(-90.0, 90.0);
  Pointer pointer;
  for(int i = 0; i < 200; ++i)
  {
    double alpha = a(rng), beta = a(rng), gamma = g(rng);
    pointer.updateW3C(alpha, beta, gamma);
    Coord3D expected{
        -std::sin(alpha * deg) * std::cos(beta * deg),
        std::cos(alpha * deg) * std::cos(beta * deg), std::sin(beta * deg)};
    checkDirection(pointer.direction, expected, 1e-6);
  }
}

TEST_CASE("Pointer takes quaternions and other device axes", "[descriptors][pointer]")
{
  Pointer pointer;

  // A quarter turn clockwise seen from above.
  pointer.update(axisAngle({0.0, 0.0, -1.0}, 90.0 * deg));
  CHECK(pointer.azimuth == Catch::Approx(90.0));

  // Phone held upright facing the front: the back camera (-z) looks forward.
  pointer.axis = {0.0, 0.0, -1.0};
  pointer.updateW3C(0.0, 90.0, 0.0);
  checkDirection(pointer.direction, {0.0, 1.0, 0.0});

  // A non-unit quaternion and a non-unit axis give the same direction.
  pointer.axis = {0.0, 3.0, 0.0};
  Quaternion q = fromW3C(20.0, 10.0, 5.0);
  pointer.update(q);
  Coord3D unit = pointer.direction;
  pointer.update({2.0 * q.w, 2.0 * q.x, 2.0 * q.y, 2.0 * q.z});
  checkDirection(pointer.direction, unit);
  CHECK(norm(pointer.direction) == Catch::Approx(1.0));
}

TEST_CASE("Pointer center turns the heading only", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.updateW3C(-37.0, 20.0, 0.0); // azimuth 37, elevation 20
  pointer.center(120.0);
  CHECK(pointer.azimuth == Catch::Approx(120.0));
  CHECK(pointer.elevation == Catch::Approx(20.0));

  // Turning the device 30 degrees to the right moves the output with it.
  pointer.updateW3C(-67.0, 20.0, 0.0);
  CHECK(pointer.azimuth == Catch::Approx(150.0));

  // center() also drops the tilt an alignment added.
  pointer.alignTo(direction(0.0, 45.0));
  pointer.center(0.0);
  CHECK(pointer.elevation == Catch::Approx(20.0));
}

TEST_CASE("Pointer alignTo lands exactly on the target", "[descriptors][pointer]")
{
  std::mt19937 rng(11);
  std::uniform_real_distribution<double> az(-180.0, 180.0);
  std::uniform_real_distribution<double> el(-30.0, 89.0);
  Pointer pointer;
  for(int i = 0; i < 200; ++i)
  {
    pointer.update(randomOrientation(rng));
    pointer.setCalibration(randomOrientation(rng));
    Coord3D target = direction(az(rng), el(rng));
    pointer.alignTo(target);
    checkDirection(pointer.direction, target);

    // The same orientation keeps landing there after the alignment.
    Quaternion again = fromW3C(0.0, 0.0, 0.0);
    pointer.update(again);
    pointer.alignTo(target);
    pointer.update(again);
    checkDirection(pointer.direction, target, 1e-6);
  }
}

TEST_CASE("Pointer alignment keeps a level sweep level", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.updateW3C(0.0, 10.0, 0.0); // azimuth 0, elevation 10
  pointer.alignTo(direction(50.0, 10.0));

  // Same elevation on both sides: the alignment is a pure turn.
  pointer.updateW3C(-90.0, 10.0, 0.0); // the device turns 90 degrees right
  CHECK(pointer.azimuth == Catch::Approx(140.0));
  CHECK(pointer.elevation == Catch::Approx(10.0));
}

TEST_CASE("Pointer alignment only tilts near the zenith", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.updateW3C(0.0, 70.0, 0.0); // azimuth 0, elevation 70
  pointer.alignTo(direction(90.0, 85.0));
  checkDirection(pointer.direction, direction(90.0, 85.0));

  // Above alignFadeEnd there is no turn: the calibration is the shortest
  // rotation between the two directions.
  const Quaternion& q = pointer.calibration();
  double rotation = 2.0 * std::acos(pointer_math::clamp(std::fabs(q.w), 0.0, 1.0)) / deg;
  CHECK(rotation == Catch::Approx(angleBetween(direction(0.0, 70.0), direction(90.0, 85.0))));
}

TEST_CASE("Pointer hold-and-release alignment", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.updateW3C(0.0, 0.0, 0.0);
  pointer.center(0.0);

  // The cursor is at azimuth 0. The user holds, turns the device until it
  // points at the cursor (which the drifted sensor reads as azimuth 25,
  // elevation -5), and lets go.
  pointer.beginAlign();
  pointer.updateW3C(-25.0, -5.0, 0.0);
  CHECK(pointer.aligning);
  checkDirection(pointer.direction, {0.0, 1.0, 0.0});
  checkDirection(pointer.rawDirection, direction(25.0, -5.0));
  pointer.endAlign();
  CHECK_FALSE(pointer.aligning);
  checkDirection(pointer.direction, {0.0, 1.0, 0.0});

  // From now on that device direction is the front.
  pointer.updateW3C(-25.0, -5.0, 0.0);
  checkDirection(pointer.direction, {0.0, 1.0, 0.0});

  // cancelAlign releases the cursor and keeps the calibration.
  Quaternion before = pointer.calibration();
  pointer.beginAlign();
  pointer.updateW3C(-60.0, -5.0, 0.0);
  pointer.cancelAlign();
  CHECK_FALSE(pointer.aligning);
  CHECK(pointer.calibration().w == Catch::Approx(before.w));
  CHECK(pointer.calibration().z == Catch::Approx(before.z));
  checkDirection(pointer.direction, rotate(before, pointer.rawDirection));
}

TEST_CASE("Pointer calibration round-trips and resets", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.updateW3C(-10.0, 5.0, 0.0);
  pointer.alignTo(direction(80.0, 30.0));
  Quaternion saved = pointer.calibration();

  Pointer other;
  other.updateW3C(-10.0, 5.0, 0.0);
  other.setCalibration(saved);
  checkDirection(other.direction, direction(80.0, 30.0));

  other.resetCalibration();
  checkDirection(other.direction, other.rawDirection);
  other.reset();
  checkDirection(other.direction, {0.0, 1.0, 0.0});
}

TEST_CASE("Pointer smoothing follows its time constant", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.smoothing = 0.1;
  pointer.updateW3C(0.0, 0.0, 0.0, 0.0);
  checkDirection(pointer.direction, {0.0, 1.0, 0.0});

  // After one time constant, e^-1 of the 60 degree step is left.
  pointer.updateW3C(-60.0, 0.0, 0.0, 0.1);
  CHECK(pointer.azimuth == Catch::Approx(60.0 * (1.0 - std::exp(-1.0))));

  // Without dt the output jumps.
  pointer.updateW3C(-60.0, 0.0, 0.0);
  CHECK(pointer.azimuth == Catch::Approx(60.0));
}

TEST_CASE("PointerSphere from the centre keeps the angles", "[descriptors][pointer]")
{
  PointerSphere dome;
  dome.radius = 9.0;
  std::mt19937 rng(3);
  std::uniform_real_distribution<double> az(-179.0, 179.0);
  std::uniform_real_distribution<double> el(-80.0, 80.0);
  for(int i = 0; i < 100; ++i)
  {
    double a = az(rng), e = el(rng);
    REQUIRE(dome.update(direction(a, e)));
    CHECK(dome.azimuth == Catch::Approx(a));
    CHECK(dome.elevation == Catch::Approx(e));
    CHECK(norm(dome.point) == Catch::Approx(9.0));
  }
}

TEST_CASE("PointerSphere corrects an off-centre seat", "[descriptors][pointer]")
{
  PointerSphere dome;
  dome.radius = 9.0;
  dome.eye = {5.0, 0.0, 0.0};

  // Pointing at right angles to the offset: the largest error, asin(d / R).
  REQUIRE(dome.update({0.0, 1.0, 0.0}));
  CHECK(dome.azimuth == Catch::Approx(std::asin(5.0 / 9.0) / deg));
  CHECK(dome.elevation == Catch::Approx(0.0).margin(1e-9));

  // Pointing along the offset: no error.
  REQUIRE(dome.update({1.0, 0.0, 0.0}));
  CHECK(dome.azimuth == Catch::Approx(90.0));

  // directionTo is the inverse of update.
  std::mt19937 rng(5);
  std::uniform_real_distribution<double> az(-179.0, 179.0);
  std::uniform_real_distribution<double> el(-60.0, 85.0);
  dome.eye = {2.0, -3.0, -1.5};
  for(int i = 0; i < 100; ++i)
  {
    double a = az(rng), e = el(rng);
    REQUIRE(dome.update(dome.directionTo(a, e)));
    CHECK(dome.azimuth == Catch::Approx(a));
    CHECK(dome.elevation == Catch::Approx(e));
  }
}

TEST_CASE("PointerSphere from outside hits the near side", "[descriptors][pointer]")
{
  PointerSphere globe;
  globe.radius = 1.0;
  globe.eye = {0.0, -3.0, 0.0};
  REQUIRE(globe.update({0.0, 1.0, 0.0}));
  CHECK(globe.point.y == Catch::Approx(-1.0));
  CHECK_FALSE(globe.update({0.0, -1.0, 0.0}));
  CHECK_FALSE(globe.update({0.0, 0.0, 1.0}));
  CHECK_FALSE(globe.hit);
}

TEST_CASE("PointerSphere projects to fisheye and equirectangular", "[descriptors][pointer]")
{
  PointerSphere dome;
  dome.fov = 180.0;
  REQUIRE(dome.update(direction(0.0, 0.0)));
  CHECK(dome.fisheye.x == Catch::Approx(0.0).margin(1e-9));
  CHECK(dome.fisheye.y == Catch::Approx(-1.0));
  REQUIRE(dome.update(direction(90.0, 0.0)));
  CHECK(dome.fisheye.x == Catch::Approx(1.0));
  CHECK(dome.fisheye.y == Catch::Approx(0.0).margin(1e-9));
  REQUIRE(dome.update({0.0, 0.0, 1.0}));
  CHECK(dome.fisheye.x == Catch::Approx(0.0).margin(1e-9));
  CHECK(dome.fisheye.y == Catch::Approx(0.0).margin(1e-9));

  // A 210 degree image reaches 15 degrees below the horizon.
  Coord2D edge = PointerSphere::toFisheye(180.0, -15.0, 210.0);
  CHECK(edge.y == Catch::Approx(1.0));

  double a = 0.0, e = 0.0;
  PointerSphere::fromFisheye(PointerSphere::toFisheye(-130.0, 25.0, 210.0), 210.0, a, e);
  CHECK(a == Catch::Approx(-130.0));
  CHECK(e == Catch::Approx(25.0));

  REQUIRE(dome.update(direction(90.0, 45.0)));
  CHECK(dome.equirect.x == Catch::Approx(0.5));
  CHECK(dome.equirect.y == Catch::Approx(0.5));
}

TEST_CASE("PointerPlane maps directions onto a screen", "[descriptors][pointer]")
{
  PointerPlane screen;
  screen.center = {0.0, 2.0, 0.0};
  screen.width = 2.0;
  screen.height = 1.0;

  REQUIRE(screen.update({0.0, 1.0, 0.0}));
  CHECK(screen.inside);
  CHECK(screen.position.x == Catch::Approx(0.0).margin(1e-9));
  CHECK(screen.position.y == Catch::Approx(0.0).margin(1e-9));

  // Top-right corner.
  REQUIRE(screen.update({1.0, 2.0, 0.5}));
  CHECK(screen.position.x == Catch::Approx(1.0));
  CHECK(screen.position.y == Catch::Approx(1.0));
  CHECK(screen.inside);

  // Past the right edge, still on the plane.
  REQUIRE(screen.update({2.0, 2.0, 0.0}));
  CHECK(screen.position.x == Catch::Approx(2.0));
  CHECK_FALSE(screen.inside);

  // Pointing away from the screen, or along it.
  CHECK_FALSE(screen.update({0.0, -1.0, 0.0}));
  CHECK_FALSE(screen.hit);
  CHECK_FALSE(screen.update({1.0, 0.0, 0.0}));
}

TEST_CASE("PointerPlane handles a seat and a turned screen", "[descriptors][pointer]")
{
  // A screen on the right-hand wall, seen from a seat off to one side.
  PointerPlane wall;
  wall.center = {4.0, 1.0, 1.5};
  wall.right = {0.0, 1.0, 0.0};
  wall.up = {0.0, 0.0, 1.0};
  wall.width = 3.0;
  wall.height = 2.0;
  wall.eye = {0.5, -1.0, 1.2};

  std::mt19937 rng(9);
  std::uniform_real_distribution<double> p(-1.2, 1.2);
  for(int i = 0; i < 100; ++i)
  {
    double x = p(rng), y = p(rng);
    REQUIRE(wall.update(wall.directionTo(x, y)));
    CHECK(wall.position.x == Catch::Approx(x));
    CHECK(wall.position.y == Catch::Approx(y));
  }
}

TEST_CASE("Pointer and PointerSphere align on a dome point", "[descriptors][pointer]")
{
  // An off-centre user aligns on a dome point: the target direction comes
  // from the user's seat, and the cursor lands on that point afterwards.
  PointerSphere dome;
  dome.radius = 9.0;
  dome.eye = {3.0, -4.0, 0.0};
  Pointer pointer;
  pointer.updateW3C(12.0, 8.0, 0.0);
  pointer.alignTo(dome.directionTo(30.0, 40.0));
  REQUIRE(dome.update(pointer.direction));
  CHECK(dome.azimuth == Catch::Approx(30.0));
  CHECK(dome.elevation == Catch::Approx(40.0));
}

TEST_CASE("pointer_math conjugate, perpendicular and zero quaternions",
          "[descriptors][pointer]")
{
  Quaternion q = normalize(Quaternion{0.5, -0.1, 0.7, 0.3});
  Quaternion c = conjugate(q);
  CHECK(c.w == Catch::Approx(q.w));
  CHECK(c.x == Catch::Approx(-q.x));
  CHECK(c.y == Catch::Approx(-q.y));
  CHECK(c.z == Catch::Approx(-q.z));

  // A unit quaternion times its conjugate is the identity, and the conjugate
  // undoes the rotation.
  Quaternion id = multiply(q, c);
  CHECK(id.w == Catch::Approx(1.0));
  CHECK(id.x == Catch::Approx(0.0).margin(1e-12));
  CHECK(id.y == Catch::Approx(0.0).margin(1e-12));
  CHECK(id.z == Catch::Approx(0.0).margin(1e-12));
  Coord3D v{0.3, -0.4, 0.8};
  Coord3D back = rotate(c, rotate(q, v));
  CHECK(back.x == Catch::Approx(v.x).margin(1e-12));
  CHECK(back.y == Catch::Approx(v.y).margin(1e-12));
  CHECK(back.z == Catch::Approx(v.z).margin(1e-12));

  // Both branches of perpendicular() (far from and close to the vertical).
  const Coord3D dirs[] = {{0.0, 1.0, 0.0},
                          normalize(Coord3D{1.0, 1.0, 0.5}),
                          {0.0, 0.0, 1.0},
                          {0.0, 0.0, -1.0},
                          normalize(Coord3D{0.1, 0.2, -0.95})};
  for(const Coord3D& d : dirs)
  {
    Coord3D p = perpendicular(d);
    CHECK(norm(p) == Catch::Approx(1.0));
    CHECK(dot(p, d) == Catch::Approx(0.0).margin(1e-12));
  }

  // A zero quaternion normalizes to the identity, so it is no rotation.
  Quaternion zero = normalize(Quaternion{0.0, 0.0, 0.0, 0.0});
  CHECK(zero.w == Catch::Approx(1.0));
  CHECK(zero.x == Catch::Approx(0.0).margin(1e-12));
  Pointer pointer;
  pointer.updateW3C(-30.0, 10.0, 0.0);
  pointer.setCalibration(Quaternion{0.0, 0.0, 0.0, 0.0});
  checkDirection(pointer.direction, pointer.rawDirection);
  checkDirection(pointer.current_value(), pointer.direction);
}

TEST_CASE("pointer_math slerp handles parallel and antiparallel vectors",
          "[descriptors][pointer]")
{
  Coord3D a = direction(30.0, 20.0);

  // Parallel and nearly parallel vectors.
  checkDirection(slerp(a, a, 0.5), a);
  Coord3D near = direction(30.5, 20.0);
  Coord3D nearHalf = slerp(a, near, 0.5);
  CHECK(norm(nearHalf) == Catch::Approx(1.0));
  CHECK(angleBetween(a, nearHalf) == Catch::Approx(angleBetween(a, near) / 2.0).margin(1e-6));
  checkDirection(slerp(a, near, 1.0), near);

  // The general case keeps a constant angular speed.
  checkDirection(slerp(direction(0.0, 0.0), direction(90.0, 0.0), 0.5), direction(45.0, 0.0));

  // Antiparallel vectors turn about an axis perpendicular to both.
  Coord3D opposite = scale(a, -1.0);
  Coord3D half = slerp(a, opposite, 0.5);
  CHECK(norm(half) == Catch::Approx(1.0));
  CHECK(dot(half, a) == Catch::Approx(0.0).margin(1e-9));
  CHECK(angleBetween(a, slerp(a, opposite, 0.25)) == Catch::Approx(45.0));
  checkDirection(slerp(a, opposite, 0.0), a);
  checkDirection(slerp(a, opposite, 1.0), opposite);

  // Nearly antiparallel vectors still end on the target, along the great
  // circle through both.
  Coord3D almost = direction(211.0, -20.0);
  REQUIRE(dot(a, almost) < -0.9995);
  checkDirection(slerp(a, almost, 1.0), almost);
  Coord3D almostHalf = slerp(a, almost, 0.5);
  CHECK(angleBetween(a, almostHalf) == Catch::Approx(angleBetween(a, almost) / 2.0));
  CHECK(angleBetween(almostHalf, almost) == Catch::Approx(angleBetween(a, almost) / 2.0));
}

TEST_CASE("Pointer alignment turns partly inside the fade band", "[descriptors][pointer]")
{
  // With alignFadeStart at 60 and alignFadeEnd at 80, the turn covers half
  // of the azimuth difference at an elevation of 70, and the tilt does the
  // rest.
  Pointer pointer;
  pointer.updateW3C(0.0, 70.0, 0.0);  // azimuth 0, elevation 70
  Coord3D now = direction(0.0, 70.0);
  Coord3D target = direction(60.0, 60.0);
  pointer.alignTo(target);

  auto turnThenTilt = [&](double turnDeg) {
    Quaternion turn = yawRotation(turnDeg);
    Coord3D turned = rotate(turn, now);
    Coord3D axis = cross(turned, target);
    Quaternion tilt = axisAngle(normalize(axis), std::atan2(norm(axis), dot(turned, target)));
    return multiply(tilt, turn);
  };
  const Coord3D probes[] = {{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
  Quaternion expected = turnThenTilt(30.0);
  for(const Coord3D& v : probes)
  {
    checkDirection(rotate(pointer.calibration(), v), rotate(expected, v));
  }
  // A full turn or no turn would give another calibration.
  CHECK(angleBetween(rotate(pointer.calibration(), probes[0]), rotate(turnThenTilt(0.0), probes[0]))
        > 5.0);
  CHECK(angleBetween(rotate(pointer.calibration(), probes[0]), rotate(turnThenTilt(60.0), probes[0]))
        > 5.0);
  checkDirection(pointer.update(fromW3C(0.0, 70.0, 0.0)), target);
}

TEST_CASE("Pointer alignment with an empty fade band switches at alignFadeEnd",
          "[descriptors][pointer]")
{
  // Below the switch the alignment is a full turn, so a level sweep stays level.
  Pointer low;
  low.alignFadeStart = 70.0;
  low.alignFadeEnd = 70.0;
  low.updateW3C(0.0, 10.0, 0.0);
  low.alignTo(direction(50.0, 10.0));
  low.updateW3C(-90.0, 10.0, 0.0);
  CHECK(low.azimuth == Catch::Approx(140.0));
  CHECK(low.elevation == Catch::Approx(10.0));

  // At or above it the alignment only tilts, so the calibration is the
  // shortest rotation between the two directions.
  Pointer high;
  high.alignFadeStart = 70.0;
  high.alignFadeEnd = 70.0;
  high.updateW3C(0.0, 70.0, 0.0);
  high.alignTo(direction(90.0, 75.0));
  const Quaternion& q = high.calibration();
  double rotation = 2.0 * std::acos(pointer_math::clamp(std::fabs(q.w), 0.0, 1.0)) / deg;
  CHECK(rotation == Catch::Approx(angleBetween(direction(0.0, 70.0), direction(90.0, 75.0))));
}

TEST_CASE("Pointer aligns onto the direction opposite to the device",
          "[descriptors][pointer]")
{
  // The back camera points at the zenith, and the user declares that it
  // points at the nadir. No turn applies, and the tilt is a half turn.
  Pointer pointer;
  pointer.axis = {0.0, 0.0, 1.0};
  pointer.update(Quaternion{});
  checkDirection(pointer.rawDirection, {0.0, 0.0, 1.0});
  pointer.alignTo({0.0, 0.0, -1.0});
  checkDirection(pointer.direction, {0.0, 0.0, -1.0});

  // The calibration itself maps the device direction onto the target.
  pointer.update(Quaternion{});
  checkDirection(pointer.direction, {0.0, 0.0, -1.0});
  const Quaternion& q = pointer.calibration();
  CHECK(std::fabs(q.w) == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Pointer goes to its first direction without smoothing", "[descriptors][pointer]")
{
  Pointer pointer;
  pointer.smoothing = 1.0;
  const Quaternion toTheRight = yawRotation(90.0);

  pointer.update(toTheRight, 0.01);
  CHECK(pointer.azimuth == Catch::Approx(90.0));

  // The second update glides.
  pointer.update(yawRotation(0.0), 0.01);
  CHECK(pointer.azimuth > 80.0);
  CHECK(pointer.azimuth < 90.0);

  pointer.reset();
  pointer.update(toTheRight, 0.01);
  CHECK(pointer.azimuth == Catch::Approx(90.0));
}

TEST_CASE("Pointer reads the orientation filters", "[descriptors][pointer]")
{
  // The x axis of the room of the filters points to the magnetic north.
  const Coord3D up{0.0, 0.0, 1.0}, field{0.342, 0.0, -0.940};
  const auto pointingAt = [&](double bearing, double elevation) {
    // The device starts with its y axis to the north, turns clockwise and tilts.
    const Quaternion pose = multiply(
        axisAngle(up, -(90.0 + bearing) * deg), axisAngle({1.0, 0.0, 0.0}, elevation * deg));
    Imu9Axis imu{};
    imu.accl = rotate(conjugate(pose), up);
    imu.magn = rotate(conjugate(pose), field);
    MahonyQuaternionFilter filter;
    filter.startFrom(imu);
    filter.updateWithPeriod(imu, 0.01);
    return filter.getQuaternion();
  };

  Pointer pointer;
  pointer.update(pointingAt(0.0, 0.0));
  CHECK(pointer.azimuth == Catch::Approx(90.0));

  pointer.center(0.0);
  for(double bearing : {0.0, 45.0, 90.0, -120.0})
  {
    for(double elevation : {-30.0, 0.0, 60.0})
    {
      CAPTURE(bearing, elevation);
      pointer.update(pointingAt(bearing, elevation));
      CHECK(pointer.azimuth == Catch::Approx(bearing).margin(1e-6));
      CHECK(pointer.elevation == Catch::Approx(elevation).margin(1e-6));
    }
  }
}
