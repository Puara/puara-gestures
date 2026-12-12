#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Derivative computes velocity, acceleration, and jerk",
          "[descriptors][derivative]")
{
  Derivative d;

  // First sample anchors; no derivative yet.
  d.update(0.0, 0.1);
  CHECK(d.velocity == Catch::Approx(0.0).margin(1e-9));

  // Move 1.0 over 0.1 s -> velocity 10.
  d.update(1.0, 0.1);
  CHECK(d.position == Catch::Approx(1.0).margin(1e-9));
  CHECK(d.velocity == Catch::Approx(10.0).margin(1e-9));

  // Move another 1.0 over 0.1 s -> velocity still 10, acceleration 0.
  d.update(2.0, 0.1);
  CHECK(d.velocity == Catch::Approx(10.0).margin(1e-9));
  CHECK(d.acceleration == Catch::Approx(0.0).margin(1e-9));

  // Jump to 5.0 over 0.1 s -> velocity 30, acceleration (30-10)/0.1 = 200.
  d.update(5.0, 0.1);
  CHECK(d.velocity == Catch::Approx(30.0).margin(1e-9));
  CHECK(d.acceleration == Catch::Approx(200.0).margin(1e-9));
}

TEST_CASE("Derivative ties external data", "[descriptors][derivative]")
{
  double position = 0.0;
  Derivative d;
  CHECK(d.tie(&position) == 1);

  position = 2.0;
  CHECK(d.update() == 1);  // first (clock) sample anchors

  Derivative untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Derivative treats a zero or negative time step as a new anchor",
          "[descriptors][derivative]")
{
  Derivative d;
  d.update(0.0, 0.1);
  d.update(1.0, 0.1);
  REQUIRE(d.velocity == Catch::Approx(10.0).margin(1e-9));

  // With no elapsed time the position moves and the derivatives hold.
  d.update(5.0, 0.0);
  CHECK(d.position == Catch::Approx(5.0).margin(1e-9));
  CHECK(d.velocity == Catch::Approx(10.0).margin(1e-9));

  // The next step is measured from the new anchor, without a spike.
  d.update(6.0, 0.1);
  CHECK(d.velocity == Catch::Approx(10.0).margin(1e-9));
  CHECK(d.acceleration == Catch::Approx(0.0).margin(1e-9));

  // A negative step is treated like a zero step.
  d.update(-4.0, -0.1);
  CHECK(d.position == Catch::Approx(-4.0).margin(1e-9));
  CHECK(d.velocity == Catch::Approx(10.0).margin(1e-9));
  d.update(-5.0, 0.1);
  CHECK(d.velocity == Catch::Approx(-10.0).margin(1e-9));
  CHECK(d.acceleration == Catch::Approx(-200.0).margin(1e-9));
  CHECK(d.jerk == Catch::Approx(-2000.0).margin(1e-6));
}

TEST_CASE("Derivative takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][derivative]")
{
  // The first clocked sample only anchors the derivative.
  Derivative direct;
  CHECK(direct.update(Coord1D{3.0}) == Catch::Approx(0.0).margin(1e-12));
  CHECK(direct.position == Catch::Approx(3.0).margin(1e-12));
  CHECK(direct.current_value() == Catch::Approx(0.0).margin(1e-12));

  Coord1D reading{2.0};
  Derivative tiedCoord;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.position == Catch::Approx(2.0).margin(1e-12));

  double position = -1.5;
  Derivative tied(&position);
  CHECK(tied.update() == 1);
  CHECK(tied.position == Catch::Approx(-1.5).margin(1e-12));
  CHECK(tied.current_value() == Catch::Approx(0.0).margin(1e-12));
}

TEST_CASE("Derivative reset() behaves like a fresh differentiator",
          "[descriptors][derivative]")
{
  Derivative used;
  used.update(0.0, 0.1);
  used.update(1.0, 0.1);
  used.update(3.0, 0.1);
  REQUIRE(used.acceleration == Catch::Approx(100.0).margin(1e-9));

  used.reset();
  CHECK(used.position == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.velocity == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.acceleration == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.jerk == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-12));

  // Without the reset the first sample would differentiate against 3.0.
  Derivative fresh;
  const double values[] = {10.0, 10.5, 11.5, 11.0};
  for(double v : values)
  {
    CHECK(used.update(v, 0.05) == Catch::Approx(fresh.update(v, 0.05)).margin(1e-9));
    CHECK(used.position == Catch::Approx(fresh.position).margin(1e-9));
    CHECK(used.acceleration == Catch::Approx(fresh.acceleration).margin(1e-9));
    CHECK(used.jerk == Catch::Approx(fresh.jerk).margin(1e-6));
  }
  CHECK(used.velocity == Catch::Approx(-10.0).margin(1e-9));
}
