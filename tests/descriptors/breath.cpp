#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Breath tracks envelope and note start/stop", "[descriptors][breath]")
{
  Breath breath;
  breath.attack = 1.0;   // instant follow for a deterministic test
  breath.release = 1.0;
  breath.onThreshold = 2.0;
  breath.offThreshold = 1.0;
  breath.articulation = 0.5;

  // Below onThreshold: no note.
  breath.update(0.5);
  CHECK(breath.active == false);
  CHECK(breath.onset == false);

  // Rising past onThreshold starts a note (and a first attack).
  breath.update(3.0);
  CHECK(breath.pressure == Catch::Approx(3.0).margin(1e-9));
  CHECK(breath.active == true);
  CHECK(breath.onset == true);
  CHECK(breath.polarity == 1);

  // Sustained: still active, no new onset.
  breath.update(3.0);
  CHECK(breath.active == true);
  CHECK(breath.onset == false);
  CHECK(breath.tongued == false);

  // Dropping to/below offThreshold ends the note.
  breath.update(0.0);
  CHECK(breath.active == false);
  CHECK(breath.ended == true);
}

TEST_CASE("Breath detects tonguing while blowing", "[descriptors][breath]")
{
  Breath breath;
  breath.attack = 1.0;
  breath.release = 1.0;
  breath.onThreshold = 1.0;
  breath.offThreshold = 0.5;
  breath.articulation = 1.0;

  breath.update(3.0);  // onset (not counted as tongued)
  CHECK(breath.onset == true);
  CHECK(breath.tongued == false);

  breath.update(3.0);  // steady, velocity 0
  CHECK(breath.tongued == false);

  // Sharp rise while still blowing: a tongued re-articulation.
  breath.update(6.0);
  CHECK(breath.active == true);
  CHECK(breath.tongued == true);

  // Steady again re-arms; no repeated tongued without a fresh rise.
  breath.update(6.0);
  CHECK(breath.tongued == false);
}

TEST_CASE("Breath reports blow/draw polarity from a bipolar sensor",
          "[descriptors][breath]")
{
  Breath breath;
  breath.attack = 1.0;
  breath.release = 1.0;
  breath.onThreshold = 1.0;
  breath.offThreshold = 0.5;

  breath.update(4.0);
  CHECK(breath.polarity == 1);
  CHECK(breath.pressure == Catch::Approx(4.0).margin(1e-9));  // envelope tracks magnitude

  breath.update(-4.0);
  CHECK(breath.polarity == -1);
  CHECK(breath.pressure == Catch::Approx(4.0).margin(1e-9));  // still positive loudness
}

TEST_CASE("Breath ties external data", "[descriptors][breath]")
{
  double pressure = 0.0;
  Breath breath;
  breath.attack = 1.0;
  breath.onThreshold = 1.0;
  CHECK(breath.tie(&pressure) == 1);

  pressure = 3.0;
  CHECK(breath.update() == 1);
  CHECK(breath.current_value() == Catch::Approx(3.0).margin(1e-9));
  CHECK(breath.active == true);

  Breath untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Breath takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][breath]")
{
  Breath direct;
  direct.attack = 1.0;
  direct.onThreshold = 1.0;
  CHECK(direct.update(Coord1D{-2.0}) == Catch::Approx(2.0).margin(1e-9));
  CHECK(direct.polarity == -1);
  CHECK(direct.raw == Catch::Approx(-2.0).margin(1e-9));

  Coord1D reading{3.0};
  Breath tiedCoord;
  tiedCoord.attack = 1.0;
  tiedCoord.onThreshold = 1.0;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.current_value() == Catch::Approx(3.0).margin(1e-9));
  CHECK(tiedCoord.onset == true);

  double pressure = 0.5;
  Breath tied(&pressure);
  tied.attack = 0.5;
  CHECK(tied.update() == 1);
  CHECK(tied.current_value() == Catch::Approx(0.25).margin(1e-9));
}

TEST_CASE("Breath reset() behaves like a fresh breath controller", "[descriptors][breath]")
{
  Breath used;
  used.attack = 0.5;
  used.release = 0.5;
  used.onThreshold = 1.0;
  used.offThreshold = 0.5;
  used.articulation = 0.4;

  // Leave the controller blowing, with a rising pressure.
  used.update(4.0);
  used.update(-4.0);
  REQUIRE(used.active == true);

  used.reset();
  CHECK(used.pressure == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.raw == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.velocity == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.active == false);
  CHECK(used.onset == false);
  CHECK(used.ended == false);
  CHECK(used.tongued == false);
  CHECK(used.polarity == 0);
  CHECK(used.attack == Catch::Approx(0.5));  // configuration kept

  // Without the reset the envelope would start from 3 and the first sample
  // would not be an onset.
  Breath fresh;
  fresh.attack = 0.5;
  fresh.release = 0.5;
  fresh.onThreshold = 1.0;
  fresh.offThreshold = 0.5;
  fresh.articulation = 0.4;
  const double values[] = {2.0, 2.0, 4.0, 0.0, 0.0};
  for(double v : values)
  {
    CHECK(used.update(v) == Catch::Approx(fresh.update(v)).margin(1e-12));
    CHECK(used.velocity == Catch::Approx(fresh.velocity).margin(1e-12));
    CHECK(used.active == fresh.active);
    CHECK(used.onset == fresh.onset);
    CHECK(used.ended == fresh.ended);
    CHECK(used.tongued == fresh.tongued);
    CHECK(used.polarity == fresh.polarity);
  }
}
