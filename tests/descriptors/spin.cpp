#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Spin integrates angular velocity into angle, turns, and direction",
          "[descriptors][spin]")
{
  Spin spin;
  spin.revolution = 360.0;  // degrees per full turn

  // First sample has no elapsed time: sets velocity, no angle yet.
  spin.update(90.0, 0.0);
  CHECK(spin.velocity == Catch::Approx(90.0).margin(1e-9));
  CHECK(spin.angle == Catch::Approx(0.0).margin(1e-9));
  CHECK(spin.direction == 1);

  // 90 deg/s for 2 s -> 180 deg, half a turn.
  spin.update(90.0, 2.0);
  CHECK(spin.angle == Catch::Approx(180.0).margin(1e-9));
  CHECK(spin.revolutions == Catch::Approx(0.5).margin(1e-9));
  CHECK(spin.turns == 0);

  // Another 90 deg/s for 2 s -> 360 deg total, one full turn.
  spin.update(90.0, 2.0);
  CHECK(spin.angle == Catch::Approx(360.0).margin(1e-9));
  CHECK(spin.turns == 1);

  // Reverse direction.
  spin.update(-90.0, 1.0);
  CHECK(spin.direction == -1);
  CHECK(spin.angle == Catch::Approx(270.0).margin(1e-9));
}

TEST_CASE("Spin deadzone suppresses small rates", "[descriptors][spin]")
{
  Spin spin;
  spin.deadzone = 5.0;

  spin.update(3.0, 0.0);   // within deadzone
  spin.update(3.0, 10.0);  // should not accumulate
  CHECK(spin.velocity == Catch::Approx(0.0).margin(1e-9));
  CHECK(spin.angle == Catch::Approx(0.0).margin(1e-9));
  CHECK(spin.direction == 0);
}

TEST_CASE("Spin ties external data", "[descriptors][spin]")
{
  double gyro = 0.0;
  Spin spin;
  CHECK(spin.tie(&gyro) == 1);

  gyro = 45.0;
  CHECK(spin.update() == 1);
  CHECK(spin.velocity == Catch::Approx(45.0).margin(1e-9));

  Spin untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Spin3D reports per-axis velocity and overall speed", "[descriptors][spin]")
{
  Spin3D spin3d;
  spin3d.update(3.0, 4.0, 0.0, 1.0);

  auto v = spin3d.current_value();
  CHECK(v.x == Catch::Approx(3.0).margin(1e-9));
  CHECK(v.y == Catch::Approx(4.0).margin(1e-9));
  CHECK(spin3d.magnitude() == Catch::Approx(5.0).margin(1e-9));
}

TEST_CASE("Spin treats a negative time step as no elapsed time", "[descriptors][spin]")
{
  Spin spin;
  spin.update(90.0, 1.0);
  CHECK(spin.angle == Catch::Approx(90.0).margin(1e-9));

  // A negative dt must not unwind the angle.
  spin.update(90.0, -1.0);
  CHECK(spin.velocity == Catch::Approx(90.0).margin(1e-9));
  CHECK(spin.angle == Catch::Approx(90.0).margin(1e-9));

  // A zero dt updates the rate and direction only.
  spin.update(-45.0, 0.0);
  CHECK(spin.velocity == Catch::Approx(-45.0).margin(1e-9));
  CHECK(spin.direction == -1);
  CHECK(spin.angle == Catch::Approx(90.0).margin(1e-9));
}

TEST_CASE("Spin counts turns in radians and truncates them toward zero",
          "[descriptors][spin]")
{
  const double pi = std::acos(-1.0);
  Spin spin;
  spin.revolution = 2.0 * pi;

  // -pi rad/s for 3 s makes one and a half turns backwards.
  spin.update(-pi, 3.0);
  CHECK(spin.angle == Catch::Approx(-3.0 * pi).margin(1e-9));
  CHECK(spin.revolutions == Catch::Approx(-1.5).margin(1e-9));
  CHECK(spin.turns == -1);

  // A zero revolution has no turn count.
  spin.revolution = 0.0;
  spin.update(-pi, 1.0);
  CHECK(spin.angle == Catch::Approx(-4.0 * pi).margin(1e-9));
  CHECK(spin.revolutions == Catch::Approx(0.0).margin(1e-9));
  CHECK(spin.turns == 0);
}

TEST_CASE("Spin takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][spin]")
{
  // The first clocked sample has no elapsed time, so the angle stays at 0.
  Spin direct;
  CHECK(direct.update(Coord1D{30.0}) == Catch::Approx(30.0).margin(1e-9));
  CHECK(direct.current_value() == Catch::Approx(30.0).margin(1e-9));
  CHECK(direct.angle == Catch::Approx(0.0).margin(1e-9));

  Coord1D reading{-20.0};
  Spin tiedCoord;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.velocity == Catch::Approx(-20.0).margin(1e-9));
  CHECK(tiedCoord.direction == -1);

  double rate = 15.0;
  Spin tied(&rate);
  CHECK(tied.update() == 1);
  CHECK(tied.current_value() == Catch::Approx(15.0).margin(1e-9));
  CHECK(tied.direction == 1);
}

TEST_CASE("Spin reset() behaves like a fresh integrator", "[descriptors][spin]")
{
  Spin used;
  used.revolution = 100.0;
  used.deadzone = 1.0;
  used.update(50.0, 3.0);
  used.update(20.0);  // starts the clock
  REQUIRE(used.turns == 1);

  used.reset();
  CHECK(used.velocity == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.angle == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.revolutions == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.turns == 0);
  CHECK(used.direction == 0);
  CHECK(used.revolution == Catch::Approx(100.0).margin(1e-9));  // configuration kept

  // After the reset the clock starts again, so the first clocked sample adds
  // no angle, as on a new object.
  Spin fresh;
  fresh.revolution = 100.0;
  fresh.deadzone = 1.0;
  used.update(10.0);
  fresh.update(10.0);
  CHECK(used.angle == Catch::Approx(0.0).margin(1e-9));
  CHECK(fresh.angle == Catch::Approx(0.0).margin(1e-9));

  const double rates[] = {40.0, 0.5, -30.0};
  for(double r : rates)
  {
    used.update(r, 2.0);
    fresh.update(r, 2.0);
    CHECK(used.velocity == Catch::Approx(fresh.velocity).margin(1e-9));
    CHECK(used.angle == Catch::Approx(fresh.angle).margin(1e-9));
    CHECK(used.turns == fresh.turns);
    CHECK(used.direction == fresh.direction);
  }
  CHECK(used.angle == Catch::Approx(20.0).margin(1e-9));
}

TEST_CASE("Spin3D applies the revolution and the deadzone to all three axes",
          "[descriptors][spin]")
{
  const double pi = std::acos(-1.0);
  Spin3D spin3d;
  spin3d.set_revolution(2.0 * pi);
  spin3d.set_deadzone(0.5);
  CHECK(spin3d.x.revolution == Catch::Approx(2.0 * pi).margin(1e-12));
  CHECK(spin3d.y.revolution == Catch::Approx(2.0 * pi).margin(1e-12));
  CHECK(spin3d.z.revolution == Catch::Approx(2.0 * pi).margin(1e-12));
  CHECK(spin3d.x.deadzone == Catch::Approx(0.5).margin(1e-12));
  CHECK(spin3d.y.deadzone == Catch::Approx(0.5).margin(1e-12));
  CHECK(spin3d.z.deadzone == Catch::Approx(0.5).margin(1e-12));

  // Rates inside the deadzone are ignored on every axis.
  CHECK(spin3d.update(0.4, -0.5, 0.2, 1.0) == Catch::Approx(0.0).margin(1e-12));
  CHECK(spin3d.x.angle == Catch::Approx(0.0).margin(1e-12));
  CHECK(spin3d.y.direction == 0);
  CHECK(spin3d.z.angle == Catch::Approx(0.0).margin(1e-12));

  // pi rad/s on x, -2 pi rad/s on y and 0.75 rad/s on z for 1 s.
  double speed = spin3d.update(pi, -2.0 * pi, 0.75, 1.0);
  CHECK(speed == Catch::Approx(std::sqrt(5.0 * pi * pi + 0.5625)).margin(1e-9));
  CHECK(spin3d.x.revolutions == Catch::Approx(0.5).margin(1e-9));
  CHECK(spin3d.y.revolutions == Catch::Approx(-1.0).margin(1e-9));
  CHECK(spin3d.y.turns == -1);
  CHECK(spin3d.z.angle == Catch::Approx(0.75).margin(1e-9));
}

TEST_CASE("Spin3D tied constructor and Coord3D input read all three axes",
          "[descriptors][spin]")
{
  Coord3D gyro{1.0, -2.0, 2.0};
  Spin3D tied(&gyro);
  CHECK(tied.update() == 1);
  Coord3D v = tied.current_value();
  CHECK(v.x == Catch::Approx(1.0).margin(1e-9));
  CHECK(v.y == Catch::Approx(-2.0).margin(1e-9));
  CHECK(v.z == Catch::Approx(2.0).margin(1e-9));
  CHECK(tied.magnitude() == Catch::Approx(3.0).margin(1e-9));
  // The first clocked sample has no elapsed time.
  CHECK(tied.x.angle == Catch::Approx(0.0).margin(1e-9));

  gyro = Coord3D{0.0, 3.0, 4.0};
  CHECK(tied.update() == 1);
  CHECK(tied.magnitude() == Catch::Approx(5.0).margin(1e-9));
  CHECK(tied.x.direction == 0);

  Spin3D untied;
  CHECK(untied.update() == 0);

  Spin3D direct;
  CHECK(direct.update(Coord3D{2.0, 3.0, 6.0}) == Catch::Approx(7.0).margin(1e-9));
  CHECK(direct.y.velocity == Catch::Approx(3.0).margin(1e-9));
  CHECK(direct.z.angle == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Spin3D reset() behaves like a fresh object", "[descriptors][spin]")
{
  Spin3D used;
  used.set_revolution(10.0);
  used.update(5.0, -5.0, 2.0, 3.0);
  REQUIRE(used.x.turns == 1);
  REQUIRE(used.y.turns == -1);

  used.reset();
  Coord3D v = used.current_value();
  CHECK(v.x == Catch::Approx(0.0).margin(1e-12));
  CHECK(v.y == Catch::Approx(0.0).margin(1e-12));
  CHECK(v.z == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.x.angle == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.y.angle == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.z.angle == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.y.turns == 0);
  CHECK(used.z.revolution == Catch::Approx(10.0).margin(1e-12));  // configuration kept

  Spin3D fresh;
  fresh.set_revolution(10.0);
  CHECK(used.update(1.0, 2.0, 3.0, 2.0) == Catch::Approx(fresh.update(1.0, 2.0, 3.0, 2.0)));
  CHECK(used.x.angle == Catch::Approx(fresh.x.angle).margin(1e-12));
  CHECK(used.y.angle == Catch::Approx(fresh.y.angle).margin(1e-12));
  CHECK(used.z.angle == Catch::Approx(6.0).margin(1e-12));
  CHECK(used.z.turns == fresh.z.turns);
}
