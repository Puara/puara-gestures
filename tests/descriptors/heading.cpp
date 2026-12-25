#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Heading computes a level compass bearing", "[descriptors][heading]")
{
  Heading heading;

  // Device flat (+1 g on z). Magnetic north along +x (in front) -> heading 0.
  Coord3D level{0.0, 0.0, 1.0};
  CHECK(heading.update(level, Coord3D{1.0, 0.0, 0.0}) == Catch::Approx(0.0).margin(1e-6));

  // North on the left (+y): the device faces east -> heading 90 deg.
  CHECK(heading.update(level, Coord3D{0.0, 1.0, 0.0}) == Catch::Approx(90.0).margin(1e-6));

  // Field along -x -> heading 180 deg.
  CHECK(heading.update(level, Coord3D{-1.0, 0.0, 0.0}) == Catch::Approx(180.0).margin(1e-6));

  // Heading is always wrapped into [0, 360).
  CHECK(heading.heading >= 0.0);
  CHECK(heading.heading < 360.0);
}

TEST_CASE("Heading applies magnetic declination", "[descriptors][heading]")
{
  Heading heading;
  heading.declination = 10.0;

  Coord3D level{0.0, 0.0, 1.0};
  CHECK(heading.update(level, Coord3D{1.0, 0.0, 0.0}) == Catch::Approx(10.0).margin(1e-6));
}

TEST_CASE("Heading is tilt-compensated for roll", "[descriptors][heading]")
{
  Heading heading;

  // Level, north along +x -> heading 0.
  double level = heading.update(Coord3D{0.0, 0.0, 1.0}, Coord3D{1.0, 0.0, 0.0});

  // Rolled 90 deg (gravity on +y) but the horizontal field is still +x:
  // compensation should keep the heading at ~0, not swing with the tilt.
  double rolled = heading.update(Coord3D{0.0, 1.0, 0.0}, Coord3D{1.0, 0.0, 0.0});
  CHECK(rolled == Catch::Approx(level).margin(1e-6));
}

TEST_CASE("Heading, Tilt and the orientation filters agree on the axes",
          "[descriptors][heading]")
{
  using namespace rotation_math;
  // Room: x to the magnetic north, y to the west, z up. The field of the
  // northern hemisphere also points down, here by 70 degrees.
  const Coord3D up{0.0, 0.0, 1.0};
  const Coord3D field{std::cos(70.0 * deg), 0.0, -std::sin(70.0 * deg)};

  for(double bearing = 0.0; bearing < 360.0; bearing += 45.0)
  {
    for(double elevation = -75.0; elevation <= 75.0; elevation += 25.0)
    {
      for(double bank = -150.0; bank <= 150.0; bank += 50.0)
      {
        CAPTURE(bearing, elevation, bank);
        // Turn clockwise to the bearing, raise the front, then raise the left side.
        const Quaternion device = multiply(
            multiply(
                axisAngle({0.0, 0.0, 1.0}, -bearing * deg),
                axisAngle({0.0, 1.0, 0.0}, -elevation * deg)),
            axisAngle({1.0, 0.0, 0.0}, bank * deg));
        const Coord3D accl = rotate(conjugate(device), up);
        const Coord3D magn = rotate(conjugate(device), field);

        Heading compass;
        compass.update(accl, magn);
        // Compare as directions, because 0 and 360 are the same heading.
        CHECK(std::remainder(compass.heading - bearing, 360.0) == Catch::Approx(0.0).margin(1e-6));
        CHECK(compass.pitch == Catch::Approx(elevation * deg).margin(1e-9));
        CHECK(compass.roll == Catch::Approx(bank * deg).margin(1e-9));

        Tilt tilt;
        CHECK(tilt.tilt(accl, {0.0, 0.0, 0.0}, 0.01) == Catch::Approx(compass.pitch).margin(1e-9));

        // The yaw of the filters is counterclockwise, the heading is clockwise.
        MadgwickQuaternionFilter filter;
        REQUIRE(filter.startFrom({accl, {}, magn}));
        double roll = 0.0, pitch = 0.0, yaw = 0.0;
        filter.getEulerDegrees(roll, pitch, yaw);
        CHECK(std::remainder(compass.heading + yaw, 360.0) == Catch::Approx(0.0).margin(1e-6));
      }
    }
  }
}

TEST_CASE("Heading ties external IMU data", "[descriptors][heading]")
{
  Imu9Axis imu;
  Heading heading;
  CHECK(heading.tie(&imu) == 1);

  imu.accl = Coord3D{0.0, 0.0, 1.0};
  imu.magn = Coord3D{1.0, 0.0, 0.0};
  CHECK(heading.update() == 1);
  CHECK(heading.current_value() == Catch::Approx(0.0).margin(1e-6));

  Heading untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Heading wraps negative bearings into [0, 360)", "[descriptors][heading]")
{
  Heading heading;
  Coord3D level{0.0, 0.0, 1.0};

  // North on the right (-y): the raw yaw is -90 degrees, reported as 270 (west).
  CHECK(heading.update(level, Coord3D{0.0, -1.0, 0.0}) == Catch::Approx(270.0).margin(1e-6));
  CHECK(heading.heading_radians == Catch::Approx(1.5 * std::acos(-1.0)).margin(1e-9));

  // A negative declination wraps below north.
  heading.declination = -10.0;
  CHECK(heading.update(level, Coord3D{1.0, 0.0, 0.0}) == Catch::Approx(350.0).margin(1e-6));

  // A declination past a full turn wraps above it.
  heading.declination = 370.0;
  CHECK(heading.update(level, Coord3D{1.0, 0.0, 0.0}) == Catch::Approx(10.0).margin(1e-6));
}

TEST_CASE("Heading takes an Imu9Axis sample and a tied constructor",
          "[descriptors][heading]")
{
  Imu9Axis imu;
  imu.accl = Coord3D{0.0, 0.0, 1.0};
  imu.magn = Coord3D{-1.0, 0.0, 0.0};

  Heading direct;
  CHECK(direct.update(imu) == Catch::Approx(180.0).margin(1e-6));

  Heading tied(&imu);
  CHECK(tied.update() == 1);
  CHECK(tied.current_value() == Catch::Approx(180.0).margin(1e-6));
  CHECK(tied.roll == Catch::Approx(0.0).margin(1e-9));
  CHECK(tied.pitch == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Heading reset() behaves like a fresh compass", "[descriptors][heading]")
{
  Heading used;
  used.declination = 5.0;
  used.update(Coord3D{0.0, 1.0, 0.0}, Coord3D{0.0, -1.0, 0.0});
  REQUIRE(used.heading != Catch::Approx(0.0).margin(1e-6));

  used.reset();
  CHECK(used.heading == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.heading_radians == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.roll == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.pitch == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.declination == Catch::Approx(5.0));  // configuration kept

  Heading fresh;
  fresh.declination = 5.0;
  Coord3D accl{0.2, -0.1, 0.97};
  Coord3D magn{0.3, 0.4, -0.5};
  CHECK(used.update(accl, magn) == Catch::Approx(fresh.update(accl, magn)).margin(1e-12));
  CHECK(used.roll == Catch::Approx(fresh.roll).margin(1e-12));
  CHECK(used.pitch == Catch::Approx(fresh.pitch).margin(1e-12));
}
