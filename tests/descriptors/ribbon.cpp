#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Ribbon reports position, slide velocity and direction",
          "[descriptors][ribbon]")
{
  Ribbon ribbon;

  // Touch down: onset, no velocity yet.
  ribbon.update(0.5, true, 0.0);
  CHECK(ribbon.touched == true);
  CHECK(ribbon.onset == true);
  CHECK(ribbon.position == Catch::Approx(0.5).margin(1e-9));
  CHECK(ribbon.velocity == Catch::Approx(0.0).margin(1e-9));

  // Slide up by 0.1 over 0.1 s -> velocity 1.0, direction +1.
  ribbon.update(0.6, true, 0.1);
  CHECK(ribbon.position == Catch::Approx(0.6).margin(1e-9));
  CHECK(ribbon.velocity == Catch::Approx(1.0).margin(1e-9));
  CHECK(ribbon.direction == 1);

  // Slide back down.
  ribbon.update(0.5, true, 0.1);
  CHECK(ribbon.direction == -1);
  CHECK(ribbon.velocity == Catch::Approx(-1.0).margin(1e-9));
}

TEST_CASE("Ribbon does not compute velocity across a re-touch",
          "[descriptors][ribbon]")
{
  Ribbon ribbon;

  ribbon.update(0.1, true, 0.0);  // touch near one end
  ribbon.update(0.1, false, 0.0); // lift
  CHECK(ribbon.release == true);

  // New touch far away: onset resets, no giant spurious velocity.
  ribbon.update(0.9, true, 0.1);
  CHECK(ribbon.onset == true);
  CHECK(ribbon.position == Catch::Approx(0.9).margin(1e-9));
  CHECK(ribbon.velocity == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Ribbon detects a quick tap and rejects long/large touches",
          "[descriptors][ribbon]")
{
  Ribbon tapRibbon;
  tapRibbon.tapMaxTime = 200.0;
  tapRibbon.tapMaxTravel = 0.05;

  // Short touch that barely moves -> tap on release.
  tapRibbon.update(0.5, true, 0.0);
  tapRibbon.update(0.51, true, 0.05);  // +50 ms, travel 0.01
  tapRibbon.update(0.51, false, 0.0);
  CHECK(tapRibbon.release == true);
  CHECK(tapRibbon.tap == true);

  // A touch that travels too far is not a tap.
  Ribbon slideRibbon;
  slideRibbon.tapMaxTime = 200.0;
  slideRibbon.tapMaxTravel = 0.05;
  slideRibbon.update(0.2, true, 0.0);
  slideRibbon.update(0.6, true, 0.05);  // travels 0.4
  slideRibbon.update(0.6, false, 0.0);
  CHECK(slideRibbon.release == true);
  CHECK(slideRibbon.tap == false);
}

TEST_CASE("Ribbon ignores a negative time step", "[descriptors][ribbon]")
{
  Ribbon ribbon;
  ribbon.tapMaxTime = 100.0;
  ribbon.tapMaxTravel = 0.05;

  ribbon.update(0.5, true, 0.0);
  // A negative step moves the position but adds no time and no velocity.
  ribbon.update(0.52, true, -0.5);
  CHECK(ribbon.position == Catch::Approx(0.52).margin(1e-9));
  CHECK(ribbon.velocity == Catch::Approx(0.0).margin(1e-9));
  CHECK(ribbon.direction == 1);

  // 150 ms after the touch, the release is too late for a tap. Had the
  // negative step turned the clock back by 500 ms, it would have counted.
  ribbon.update(0.52, false, 0.15);
  CHECK(ribbon.release == true);
  CHECK(ribbon.tap == false);
}

TEST_CASE("Ribbon clock-based update tracks touches and positions",
          "[descriptors][ribbon]")
{
  // These checks do not depend on the elapsed time, since the tap window is
  // far longer than the test and only signs and positions are compared.
  Ribbon ribbon;
  ribbon.tapMaxTime = 1e9;
  ribbon.tapMaxTravel = 0.05;

  ribbon.update(0.4, true);
  CHECK(ribbon.onset == true);
  CHECK(ribbon.touched == true);
  CHECK(ribbon.velocity == Catch::Approx(0.0).margin(1e-12));
  CHECK(ribbon.direction == 0);

  ribbon.update(0.42, true);
  CHECK(ribbon.onset == false);
  CHECK(ribbon.position == Catch::Approx(0.42).margin(1e-12));
  CHECK(ribbon.direction == 1);
  CHECK(ribbon.velocity >= 0.0);

  ribbon.update(0.41, true);
  CHECK(ribbon.direction == -1);
  CHECK(ribbon.velocity <= 0.0);

  // Lifting after a small travel is a tap.
  ribbon.update(0.41, false);
  CHECK(ribbon.release == true);
  CHECK(ribbon.tap == true);
  CHECK(ribbon.touched == false);
  CHECK(ribbon.velocity == Catch::Approx(0.0).margin(1e-12));
  CHECK(ribbon.direction == 0);
  CHECK(ribbon.current_value() == Catch::Approx(0.41).margin(1e-12));

  // A long slide is never a tap.
  ribbon.update(0.1, true);
  ribbon.update(0.9, true);
  ribbon.update(0.9, false);
  CHECK(ribbon.release == true);
  CHECK(ribbon.tap == false);
}

TEST_CASE("Ribbon reset() behaves like a fresh ribbon", "[descriptors][ribbon]")
{
  Ribbon used;
  used.tapMaxTime = 200.0;
  used.tapMaxTravel = 0.05;
  used.update(0.2, true, 0.0);
  used.update(0.5, true, 0.1);
  REQUIRE(used.touched == true);

  used.reset();
  CHECK(used.position == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.velocity == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.direction == 0);
  CHECK(used.touched == false);
  CHECK(used.onset == false);
  CHECK(used.release == false);
  CHECK(used.tap == false);
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.tapMaxTime == Catch::Approx(200.0));  // configuration kept

  // Without the reset the first sample would continue the old touch, and its
  // travel of 0.3 would rule out the tap.
  Ribbon fresh;
  fresh.tapMaxTime = 200.0;
  fresh.tapMaxTravel = 0.05;
  const double positions[] = {0.5, 0.52, 0.52};
  const bool touches[] = {true, true, false};
  const double steps[] = {0.0, 0.05, 0.05};
  for(int i = 0; i < 3; ++i)
  {
    used.update(positions[i], touches[i], steps[i]);
    fresh.update(positions[i], touches[i], steps[i]);
    CHECK(used.onset == fresh.onset);
    CHECK(used.velocity == Catch::Approx(fresh.velocity).margin(1e-12));
    CHECK(used.release == fresh.release);
    CHECK(used.tap == fresh.tap);
  }
  CHECK(used.tap == true);
}

TEST_CASE("Ribbon explicit time steps keep fractions of a millisecond",
          "[descriptors][ribbon]")
{
  // Ten steps of 20.9 ms hold the strip for 209 ms, longer than tapMaxTime
  // (200 ms). Rounding each step down to 20 ms used to report a tap.
  Ribbon held;
  held.update(0.5, true, 0.0);
  for(int i = 0; i < 10; ++i)
  {
    held.update(0.5, true, 0.0209);
  }
  held.update(0.5, false, 0.0);
  CHECK(held.release == true);
  CHECK(held.tap == false);

  // Nine steps (188.1 ms) stay within tapMaxTime and count as a tap.
  Ribbon quick;
  quick.update(0.5, true, 0.0);
  for(int i = 0; i < 9; ++i)
  {
    quick.update(0.5, true, 0.0209);
  }
  quick.update(0.5, false, 0.0);
  CHECK(quick.release == true);
  CHECK(quick.tap == true);
}
