#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Envelope follower rises with attack and falls with release",
          "[descriptors][envelope]")
{
  Envelope envelope;
  envelope.attack = 1.0;   // jump instantly to louder input
  envelope.release = 0.0;  // never fall (hold the peak)
  envelope.rectify = true;

  CHECK(envelope.update(10.0) == Catch::Approx(10.0).margin(1e-9));
  CHECK(envelope.current_value() == Catch::Approx(10.0).margin(1e-9));
  // release = 0 holds the value when the input drops.
  CHECK(envelope.update(0.0) == Catch::Approx(10.0).margin(1e-9));

  // Half-coefficient attack moves halfway toward the target each step.
  Envelope ramp;
  ramp.attack = 0.5;
  ramp.release = 0.5;
  ramp.rectify = false;
  CHECK(ramp.update(10.0) == Catch::Approx(5.0).margin(1e-9));   // 0 + 0.5*(10-0)
  CHECK(ramp.update(10.0) == Catch::Approx(7.5).margin(1e-9));   // 5 + 0.5*(10-5)
  CHECK(ramp.update(0.0) == Catch::Approx(3.75).margin(1e-9));   // 7.5 + 0.5*(0-7.5)

  // Rectify follows the magnitude of a bipolar input.
  Envelope rect;
  rect.attack = 1.0;
  rect.release = 0.0;
  rect.rectify = true;
  CHECK(rect.update(-8.0) == Catch::Approx(8.0).margin(1e-9));
}

TEST_CASE("Envelope follower ties external data", "[descriptors][envelope]")
{
  double motion = 0.0;
  Envelope envelope;
  envelope.attack = 1.0;
  envelope.release = 0.0;
  CHECK(envelope.tie(&motion) == 1);

  motion = 5.0;
  CHECK(envelope.update() == 1);
  CHECK(envelope.current_value() == Catch::Approx(5.0).margin(1e-9));

  Envelope untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Envelope follower takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][envelope]")
{
  Envelope direct;
  direct.attack = 0.5;
  CHECK(direct.update(Coord1D{-8.0}) == Catch::Approx(4.0).margin(1e-9));

  Coord1D reading{6.0};
  Envelope tiedCoord;
  tiedCoord.attack = 1.0;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.current_value() == Catch::Approx(6.0).margin(1e-9));

  double motion = 2.0;
  Envelope tied(&motion);
  tied.attack = 0.25;
  CHECK(tied.update() == 1);
  CHECK(tied.current_value() == Catch::Approx(0.5).margin(1e-9));
}

TEST_CASE("Envelope follower reset() behaves like a fresh follower",
          "[descriptors][envelope]")
{
  Envelope used;
  used.attack = 0.5;
  used.release = 0.25;
  used.rectify = false;
  used.update(10.0);
  used.update(10.0);
  REQUIRE(used.current_value() == Catch::Approx(7.5).margin(1e-9));

  used.reset();
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.rectify == false);  // configuration kept

  Envelope fresh;
  fresh.attack = 0.5;
  fresh.release = 0.25;
  fresh.rectify = false;
  const double values[] = {4.0, -4.0, 8.0};
  for(double v : values)
  {
    CHECK(used.update(v) == Catch::Approx(fresh.update(v)).margin(1e-12));
  }
  // 0 -> 2 (attack), 2 -> 0.5 (release), 0.5 -> 4.25 (attack).
  CHECK(used.current_value() == Catch::Approx(4.25).margin(1e-12));
}
