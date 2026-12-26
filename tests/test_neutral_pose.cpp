#include "descriptors/imu_motion.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <algorithm>
#include <cmath>
#include <random>

using namespace puara_gestures;
using namespace puara_gestures::rotation_math;

namespace
{
const Coord3D x{1.0, 0.0, 0.0};
const Coord3D y{0.0, 1.0, 0.0};
const Coord3D z{0.0, 0.0, 1.0};

double degreesBetween(const Quaternion& a, const Quaternion& b)
{
  const Quaternion turn = multiply(conjugate(a), b);
  return 2.0 * std::atan2(norm({turn.x, turn.y, turn.z}), std::fabs(turn.w)) / deg;
}

double degreesBetween(const Coord3D& a, const Coord3D& b)
{
  return std::atan2(norm(cross(a, b)), dot(a, b)) / deg;
}

Quaternion randomRotation(std::mt19937& rng)
{
  std::normal_distribution<double> normal;
  return normalize(Quaternion{normal(rng), normal(rng), normal(rng), normal(rng)});
}

// A rotation that keeps the X axis of the sensor above or below the front.
Quaternion randomSlope(std::mt19937& rng)
{
  std::uniform_real_distribution<double> angle(-70.0, 70.0);
  return multiply(axisAngle(y, angle(rng) * deg), axisAngle(x, angle(rng) * deg));
}

// The instrument with its front (x) raised by `degrees`.
Quaternion raised(double degrees)
{
  return axisAngle(y, -degrees * deg);
}

// What a sensor reads of a room direction. `mounting` is the rotation from the
// axes of the sensor to those of the instrument.
Coord3D
seen(const Coord3D& room, const Quaternion& instrument, const Quaternion& mounting)
{
  return rotate(conjugate(multiply(instrument, mounting)), room);
}

// The motion of an instrument, measured by a sensor mounted in it.
std::vector<ImuSample> mounted(std::vector<ImuSample> samples, const Quaternion& mounting)
{
  for(ImuSample& s : samples)
  {
    s.accl = rotate(conjugate(mounting), s.accl);
    s.gyro = rotate(conjugate(mounting), s.gyro);
  }
  return samples;
}
}

TEST_CASE("NeutralPose does nothing before a calibration", "[neutral-pose]")
{
  const utils::NeutralPose neutral;
  const Coord3D v = neutral.apply(Coord3D{0.1, -0.2, 0.3});
  CHECK(v.x == 0.1);
  CHECK(v.y == -0.2);
  CHECK(v.z == 0.3);
  CHECK(degreesBetween(neutral.apply(axisAngle(x, 1.0)), axisAngle(x, 1.0)) < 1e-9);
}

TEST_CASE("NeutralPose learns a slope from one pose", "[neutral-pose]")
{
  std::mt19937 rng(1);
  for(int i = 0; i < 200; ++i)
  {
    const Quaternion mounting = randomSlope(rng);
    utils::NeutralPose neutral;
    // The length of the reading does not matter.
    REQUIRE(neutral.setLevel(scale(seen(z, {}, mounting), 9.81)));
    CHECK(degreesBetween(neutral.rotation, mounting) < 1e-6);
  }
}

TEST_CASE("NeutralPose learns any mounting from two poses", "[neutral-pose]")
{
  std::mt19937 rng(2);
  for(int i = 0; i < 200; ++i)
  {
    const Quaternion mounting = randomRotation(rng);
    utils::NeutralPose neutral;
    REQUIRE(neutral.setLevel(seen(z, {}, mounting)));
    REQUIRE(neutral.setFront(seen(z, raised(30.0), mounting)));
    CHECK(degreesBetween(neutral.rotation, mounting) < 1e-6);

    const Quaternion pose = randomRotation(rng);
    CHECK(degreesBetween(neutral.apply(multiply(pose, mounting)), pose) < 1e-6);

    // A new level pose keeps the front.
    REQUIRE(neutral.setLevel(seen(z, {}, mounting)));
    CHECK(degreesBetween(neutral.rotation, mounting) < 1e-6);
  }
}

TEST_CASE("NeutralPose does not depend on earlier calibrations", "[neutral-pose]")
{
  const Coord3D first = normalize(Coord3D{0.5, 0.3, 0.8});
  utils::NeutralPose once;
  once.setLevel(first);

  utils::NeutralPose often;
  for(int i = 0; i < 50; ++i)
  {
    often.setLevel(normalize(Coord3D{-0.4, 0.6, 0.5}));
    often.setLevel(normalize(Coord3D{0.2, -0.7, 0.3}));
    often.setLevel(first);
  }
  CHECK(degreesBetween(once.rotation, often.rotation) < 1e-9);
}

TEST_CASE("NeutralPose handles poses that say too little", "[neutral-pose]")
{
  utils::NeutralPose neutral;
  neutral.setLevel({0.3, 0.0, 0.9});
  const Quaternion before = neutral.rotation;

  CHECK_FALSE(neutral.setLevel({}));
  CHECK_FALSE(neutral.setFront({}));
  // 5 degrees from the level pose.
  CHECK_FALSE(neutral.setFront(seen(z, raised(5.0), before)));
  CHECK(degreesBetween(neutral.rotation, before) < 1e-9);

  // A sensor that stands on its end is level, with any front.
  for(const Coord3D& up : {x, scale(x, -1.0), normalize(Coord3D{1.0, 0.05, -0.05})})
  {
    REQUIRE(neutral.setLevel(up));
    CHECK(degreesBetween(neutral.apply(up), z) < 1e-6);
  }
  // So is one mounted upside down, and it keeps its front.
  REQUIRE(neutral.setLevel({0.0, 0.0, -1.0}));
  CHECK(degreesBetween(neutral.apply(Coord3D{0.0, 0.0, -1.0}), z) < 1e-6);
  CHECK(degreesBetween(neutral.apply(x), x) < 1e-6);
}

TEST_CASE("Tilt, Roll and Tilt_Roll read level after tare()", "[neutral-pose]")
{
  std::mt19937 rng(3);
  const auto motion = simulateImu(waving, 5.0);
  for(int i = 0; i < 20; ++i)
  {
    const Quaternion mounting = randomSlope(rng);
    const Coord3D rest = seen(z, {}, mounting);

    Tilt tilt;
    Roll roll;
    Tilt_Roll simple;
    tilt.tilt(rest, {}, 0.01);
    roll.roll(rest, {}, 0.01);
    simple.update(rest);
    tilt.tare();
    roll.tare();
    simple.tare();
    CHECK(tilt.tilt(rest, {}, 0.01) == Catch::Approx(0.0).margin(1e-6));
    CHECK(roll.roll(rest, {}, 0.01) == Catch::Approx(M_PI_2));
    simple.update(rest);
    CHECK(simple.current_tilt_value() == Catch::Approx(0.0).margin(1e-6));
    CHECK(simple.current_roll_value() == Catch::Approx(M_PI_2));

    // The angles are those of the instrument in every pose of a large movement.
    // The calibration survives reset().
    tilt.reset();
    roll.reset();
    double worst = 0.0;
    for(const ImuSample& s : mounted(motion, mounting))
    {
      const double realTilt = std::asin(clamp(s.up.x, -1.0, 1.0));
      const double realRoll = std::atan2(s.up.z, s.up.y);
      const double tiltError = tilt.tilt(s.accl, s.gyro, s.period) - realTilt;
      const double rollError
          = std::remainder(roll.roll(s.accl, s.gyro, s.period) - realRoll, 2.0 * pi);
      simple.update(s.accl);
      worst = std::max({worst, std::fabs(tiltError), std::fabs(rollError),
                        std::fabs(simple.current_tilt_value() - realTilt)});
    }
    CHECK(worst / deg < 0.1);
  }
}

TEST_CASE("The filters apply tare() and center() to their outputs", "[neutral-pose]")
{
  std::mt19937 rng(4);
  const Quaternion mounting = randomSlope(rng);
  const auto turn = [](double degrees) { return axisAngle(z, degrees * deg); };

  // The instrument is level and faces 70 degrees to the left of the north.
  const Coord3D field = normalize(Coord3D{0.4, 0.0, -0.9});
  const auto sample = [&](const Quaternion& pose) {
    return Imu9Axis{seen(z, pose, mounting), {}, seen(field, pose, mounting)};
  };
  MahonyQuaternionFilter filter;
  filter.startFrom(sample(turn(70.0)));
  filter.tare();
  CHECK(degreesBetween(filter.getQuaternion(), turn(70.0)) < 1e-6);
  CHECK(degreesBetween(filter.up(), z) < 1e-6);

  filter.center();
  CHECK(degreesBetween(filter.getQuaternion(), {}) < 1e-6);
  double roll = 1.0, pitch = 1.0, yaw = 1.0;
  filter.getEulerDegrees(roll, pitch, yaw);
  CHECK(roll == Catch::Approx(0.0).margin(1e-6));
  CHECK(pitch == Catch::Approx(0.0).margin(1e-6));
  CHECK(yaw == Catch::Approx(0.0).margin(1e-6));

  // The calibrations do not disturb the filter, which stays on its readings.
  for(int i = 0; i < 100; ++i)
  {
    filter.updateWithPeriod(sample(turn(70.0)), 0.01);
  }
  CHECK(degreesBetween(filter.getQuaternion(), {}) < 1e-6);

  // Another orientation, seen from the new front.
  const Quaternion pose = multiply(turn(30.0), raised(40.0));
  filter.startFrom(sample(multiply(turn(70.0), pose)));
  CHECK(degreesBetween(filter.getQuaternion(), pose) < 1e-6);

  // reset() keeps the neutral pose and forgets the front.
  filter.reset();
  filter.startFrom(sample(turn(70.0)));
  CHECK(degreesBetween(filter.getQuaternion(), turn(70.0)) < 1e-6);
}

TEST_CASE("Heading reads the direction of an instrument after tare()", "[neutral-pose]")
{
  std::mt19937 rng(5);
  const Coord3D field{0.4, 0.0, -0.9}; // the north is x
  const Quaternion mounting = randomSlope(rng);

  Heading heading;
  heading.tare(); // nothing to learn from yet
  heading.update(seen(z, {}, mounting), seen(field, {}, mounting));
  heading.tare();
  for(int bearing = 0; bearing < 360; bearing += 15)
  {
    CAPTURE(bearing);
    const Quaternion pose
        = multiply(axisAngle(z, -bearing * deg), multiply(raised(35.0), axisAngle(x, 0.5)));
    heading.update(seen(z, pose, mounting), seen(field, pose, mounting));
    CHECK(std::remainder(heading.heading - bearing, 360.0)
          == Catch::Approx(0.0).margin(1e-6));
    CHECK(heading.pitch / deg == Catch::Approx(35.0));
  }
}

TEST_CASE("Heading counts from center()", "[neutral-pose]")
{
  const auto field = [](double bearing) {
    return rotate(axisAngle(z, bearing * deg), {0.4, 0.0, -0.9});
  };
  Heading heading;
  heading.declination = -14.0;
  heading.update(z, field(200.0));
  CHECK(heading.heading == Catch::Approx(186.0));

  heading.center();
  CHECK(heading.heading == Catch::Approx(0.0).margin(1e-9));
  CHECK(heading.heading_radians == Catch::Approx(0.0).margin(1e-9));
  heading.update(z, field(230.0));
  CHECK(heading.heading == Catch::Approx(30.0));
  heading.update(z, field(190.0));
  CHECK(heading.heading == Catch::Approx(350.0));

  heading.center(90.0);
  CHECK(heading.heading == Catch::Approx(90.0));
  heading.update(z, field(200.0));
  CHECK(heading.heading == Catch::Approx(100.0));

  // The offset does not grow, however often the performer centres.
  for(int i = 0; i < 1000; ++i)
  {
    heading.update(z, field(i * 37.0));
    heading.center();
  }
  CHECK(std::fabs(heading.offset) <= 180.0);
}

TEST_CASE("tare() corrects Pointer in every direction", "[neutral-pose]")
{
  // The sensor is mounted 10 degrees nose up. An alignment to the front removes
  // the error there and doubles it behind, because it turns the room.
  const Quaternion mounting = axisAngle(y, -10.0 * deg);
  const auto facing = [](double degrees) { return axisAngle(z, degrees * deg); };

  Pointer aligned;
  aligned.axis = x;
  aligned.update(multiply(facing(0.0), mounting));
  CHECK(aligned.elevation == Catch::Approx(10.0));
  aligned.alignTo(rotate(facing(0.0), x));
  aligned.update(multiply(facing(180.0), mounting));
  CHECK(aligned.elevation == Catch::Approx(20.0));

  utils::NeutralPose neutral;
  neutral.setLevel(seen(z, {}, mounting));
  Pointer tared;
  tared.axis = x;
  for(double degrees : {0.0, 90.0, 180.0, 270.0})
  {
    tared.update(neutral.apply(multiply(facing(degrees), mounting)));
    CHECK(tared.elevation == Catch::Approx(0.0).margin(1e-6));
  }
}
