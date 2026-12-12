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

  // Device flat (gravity on +z). Magnetic north along +x -> heading 0.
  Coord3D level{0.0, 0.0, 1.0};
  CHECK(heading.update(level, Coord3D{1.0, 0.0, 0.0}) == Catch::Approx(0.0).margin(1e-6));

  // Field along -y -> heading 90 deg with this convention.
  CHECK(heading.update(level, Coord3D{0.0, -1.0, 0.0}) == Catch::Approx(90.0).margin(1e-6));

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

  // With the field along +y the raw yaw is -90 degrees, reported as 270.
  CHECK(heading.update(level, Coord3D{0.0, 1.0, 0.0}) == Catch::Approx(270.0).margin(1e-6));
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
