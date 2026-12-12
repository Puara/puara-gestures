#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("MultiTouch reports distance, center, scale and spread",
          "[descriptors][multitouch]")
{
  MultiTouch touch;

  // First update anchors the reference: distance 2, scale 1.
  touch.update(Coord2D{0.0, 0.0}, Coord2D{2.0, 0.0});
  CHECK(touch.distance == Catch::Approx(2.0).margin(1e-9));
  CHECK(touch.center.x == Catch::Approx(1.0).margin(1e-9));
  CHECK(touch.center.y == Catch::Approx(0.0).margin(1e-9));
  CHECK(touch.scale == Catch::Approx(1.0).margin(1e-9));

  // Spread the fingers to distance 4: scale doubles, spread +2.
  touch.update(Coord2D{0.0, 0.0}, Coord2D{4.0, 0.0});
  CHECK(touch.distance == Catch::Approx(4.0).margin(1e-9));
  CHECK(touch.scale == Catch::Approx(2.0).margin(1e-9));
  CHECK(touch.spread == Catch::Approx(2.0).margin(1e-9));
  CHECK(touch.distanceDelta == Catch::Approx(2.0).margin(1e-9));

  // Pinch back to distance 1: scale 0.5.
  touch.update(Coord2D{0.0, 0.0}, Coord2D{1.0, 0.0});
  CHECK(touch.scale == Catch::Approx(0.5).margin(1e-9));
}

TEST_CASE("MultiTouch accumulates rotation as the pair twists",
          "[descriptors][multitouch]")
{
  MultiTouch touch;
  const double pi = std::acos(-1.0);

  // Anchor along the x-axis (angle 0).
  touch.update(Coord2D{0.0, 0.0}, Coord2D{2.0, 0.0});

  // Rotate the pair to the y-axis: +90 degrees.
  touch.update(Coord2D{0.0, 0.0}, Coord2D{0.0, 2.0});
  CHECK(touch.rotation == Catch::Approx(pi / 2.0).margin(1e-9));
  CHECK(touch.rotationDelta == Catch::Approx(pi / 2.0).margin(1e-9));

  // Continue to the negative x-axis: another +90, total +180.
  touch.update(Coord2D{0.0, 0.0}, Coord2D{-2.0, 0.0});
  CHECK(touch.rotation == Catch::Approx(pi).margin(1e-9));
}

TEST_CASE("MultiTouch anchor() re-references the current geometry",
          "[descriptors][multitouch]")
{
  MultiTouch touch;
  touch.update(Coord2D{0.0, 0.0}, Coord2D{2.0, 0.0});  // reference dist 2
  touch.update(Coord2D{0.0, 0.0}, Coord2D{4.0, 0.0});  // scale 2

  touch.anchor();  // re-reference at distance 4
  CHECK(touch.scale == Catch::Approx(1.0).margin(1e-9));
  CHECK(touch.rotation == Catch::Approx(0.0).margin(1e-9));

  touch.update(Coord2D{0.0, 0.0}, Coord2D{8.0, 0.0});
  CHECK(touch.scale == Catch::Approx(2.0).margin(1e-9));
}

TEST_CASE("MultiTouch ties external touch points", "[descriptors][multitouch]")
{
  Coord2D a{0.0, 0.0}, b{3.0, 4.0};
  MultiTouch touch;
  CHECK(touch.tie(&a, &b) == 1);

  CHECK(touch.update() == 1);
  CHECK(touch.distance == Catch::Approx(5.0).margin(1e-9));  // 3-4-5 triangle

  MultiTouch untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("MultiTouch keeps the twist continuous across the -pi/pi boundary",
          "[descriptors][multitouch]")
{
  MultiTouch touch;
  const double pi = std::acos(-1.0);
  const double deg = pi / 180.0;
  auto at = [deg](double degrees) {
    return Coord2D{2.0 * std::cos(degrees * deg), 2.0 * std::sin(degrees * deg)};
  };
  const Coord2D origin{0.0, 0.0};

  touch.update(origin, at(170.0));

  // From 170 to -170 degrees is a 20 degree turn counterclockwise.
  touch.update(origin, at(-170.0));
  CHECK(touch.angle == Catch::Approx(-170.0 * deg).margin(1e-9));
  CHECK(touch.rotationDelta == Catch::Approx(20.0 * deg).margin(1e-9));
  CHECK(touch.rotation == Catch::Approx(20.0 * deg).margin(1e-9));

  // And back is a 20 degree turn clockwise.
  touch.update(origin, at(170.0));
  CHECK(touch.rotationDelta == Catch::Approx(-20.0 * deg).margin(1e-9));
  CHECK(touch.rotation == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("MultiTouch tied constructor and current_value()", "[descriptors][multitouch]")
{
  Coord2D a{1.0, 1.0}, b{1.0, 3.0};
  MultiTouch touch(&a, &b);
  CHECK(touch.update() == 1);
  CHECK(touch.distance == Catch::Approx(2.0).margin(1e-9));
  CHECK(touch.current_value() == Catch::Approx(1.0).margin(1e-9));

  b = Coord2D{1.0, 4.0};
  CHECK(touch.update() == 1);
  CHECK(touch.current_value() == Catch::Approx(1.5).margin(1e-9));
  CHECK(touch.current_value() == Catch::Approx(touch.scale).margin(1e-12));
}

TEST_CASE("MultiTouch reset() behaves like a fresh object", "[descriptors][multitouch]")
{
  MultiTouch used;
  used.update(Coord2D{0.0, 0.0}, Coord2D{2.0, 0.0});
  used.update(Coord2D{0.0, 0.0}, Coord2D{0.0, 4.0});
  REQUIRE(used.scale == Catch::Approx(2.0).margin(1e-9));

  used.reset();
  CHECK(used.distance == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.center.x == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.center.y == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.angle == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.scale == Catch::Approx(1.0).margin(1e-12));
  CHECK(used.spread == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.rotation == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.distanceDelta == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.rotationDelta == Catch::Approx(0.0).margin(1e-12));

  // The first update after the reset anchors again. Without the reset it
  // would read as a scale of 0.5 and a quarter turn back.
  MultiTouch fresh;
  const Coord2D points[][2]
      = {{{1.0, 0.0}, {2.0, 0.0}}, {{1.0, 0.0}, {1.0, 3.0}}, {{0.0, 0.0}, {-2.0, 0.0}}};
  for(const auto& p : points)
  {
    used.update(p[0], p[1]);
    fresh.update(p[0], p[1]);
    CHECK(used.scale == Catch::Approx(fresh.scale).margin(1e-12));
    CHECK(used.spread == Catch::Approx(fresh.spread).margin(1e-12));
    CHECK(used.rotation == Catch::Approx(fresh.rotation).margin(1e-12));
    CHECK(used.distanceDelta == Catch::Approx(fresh.distanceDelta).margin(1e-12));
  }
  CHECK(used.scale == Catch::Approx(2.0).margin(1e-9));
}
