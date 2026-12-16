#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Segmenter marks phrase onset and offset with hysteresis",
          "[descriptors][segmenter]")
{
  Segmenter phrase;
  phrase.onThreshold = 1.0;
  phrase.offThreshold = 0.5;
  phrase.minActiveSamples = 1;
  phrase.minSilentSamples = 1;

  // Below onThreshold: idle.
  CHECK(phrase.update(0.2) == 0);
  CHECK(phrase.onset == false);

  // Cross onThreshold: phrase starts.
  CHECK(phrase.update(2.0) == 1);
  CHECK(phrase.active == true);
  CHECK(phrase.onset == true);
  CHECK(phrase.offset == false);

  // In the hysteresis band: still active, no events.
  phrase.update(0.7);
  CHECK(phrase.active == true);
  CHECK(phrase.onset == false);

  // Fall to offThreshold: phrase ends.
  phrase.update(0.3);
  CHECK(phrase.active == false);
  CHECK(phrase.offset == true);
  CHECK(phrase.count == 1);
}

TEST_CASE("Segmenter debounces onset and offset by sample count",
          "[descriptors][segmenter]")
{
  Segmenter phrase;
  phrase.onThreshold = 1.0;
  phrase.offThreshold = 0.5;
  phrase.minActiveSamples = 3;
  phrase.minSilentSamples = 2;

  // Needs 3 consecutive above-threshold updates to confirm onset.
  phrase.update(2.0);
  CHECK(phrase.active == false);
  phrase.update(2.0);
  CHECK(phrase.active == false);
  phrase.update(2.0);
  CHECK(phrase.active == true);
  CHECK(phrase.onset == true);

  // A single dip does not end it (needs 2 consecutive below-threshold).
  phrase.update(0.0);
  CHECK(phrase.active == true);
  phrase.update(0.0);
  CHECK(phrase.active == false);
  CHECK(phrase.offset == true);
}

TEST_CASE("Segmenter ties external data", "[descriptors][segmenter]")
{
  double energy = 0.0;
  Segmenter phrase;
  phrase.onThreshold = 1.0;
  phrase.offThreshold = 0.5;
  CHECK(phrase.tie(&energy) == 1);

  energy = 2.0;
  CHECK(phrase.update() == 1);
  CHECK(phrase.active == true);

  Segmenter untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Segmenter measures the phrase duration with explicit times",
          "[descriptors][segmenter]")
{
  Segmenter phrase;
  phrase.onThreshold = 1.0;
  phrase.offThreshold = 0.5;

  phrase.update(0.0, 0);
  CHECK(phrase.duration == Catch::Approx(0.0).margin(1e-9));

  // The phrase starts at t = 100 ms.
  phrase.update(2.0, 100);
  CHECK(phrase.onset == true);
  CHECK(phrase.duration == Catch::Approx(0.0).margin(1e-9));
  CHECK(phrase.samples == 0);

  phrase.update(2.0, 150);
  CHECK(phrase.duration == Catch::Approx(50.0).margin(1e-9));
  CHECK(phrase.samples == 1);

  phrase.update(0.7, 220);
  CHECK(phrase.duration == Catch::Approx(120.0).margin(1e-9));
  CHECK(phrase.samples == 2);

  // The phrase ends at t = 400 ms and keeps its length after the offset.
  phrase.update(0.2, 400);
  CHECK(phrase.offset == true);
  CHECK(phrase.duration == Catch::Approx(300.0).margin(1e-9));
  CHECK(phrase.samples == 3);
  CHECK(phrase.count == 1);

  phrase.update(0.0, 500);
  CHECK(phrase.active == false);
  CHECK(phrase.duration == Catch::Approx(300.0).margin(1e-9));

  // A second phrase is timed from its own onset.
  phrase.update(2.0, 1000);
  CHECK(phrase.onset == true);
  CHECK(phrase.samples == 0);
  CHECK(phrase.duration == Catch::Approx(0.0).margin(1e-9));

  phrase.update(2.0, 1040);
  CHECK(phrase.duration == Catch::Approx(40.0).margin(1e-9));
  CHECK(phrase.samples == 1);
}

TEST_CASE("Segmenter takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][segmenter]")
{
  Segmenter direct;
  direct.onThreshold = 1.0;
  direct.offThreshold = 0.5;
  CHECK(direct.update(Coord1D{2.0}) == 1);
  CHECK(direct.onset == true);
  CHECK(direct.current_value() == Catch::Approx(1.0).margin(1e-9));
  CHECK(direct.update(Coord1D{0.0}) == 0);
  CHECK(direct.offset == true);
  CHECK(direct.current_value() == Catch::Approx(0.0).margin(1e-9));

  Coord1D reading{2.0};
  Segmenter tiedCoord;
  tiedCoord.onThreshold = 1.0;
  tiedCoord.offThreshold = 0.5;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  reading.x = 0.0;
  CHECK(tiedCoord.update() == 0);
  CHECK(tiedCoord.count == 1);

  double energy = 0.0;
  Segmenter tied(&energy);
  tied.onThreshold = 1.0;
  tied.offThreshold = 0.5;
  CHECK(tied.update() == 0);
  energy = 2.0;
  CHECK(tied.update() == 1);
  CHECK(tied.active == true);
}

TEST_CASE("Segmenter reset() behaves like a fresh segmenter", "[descriptors][segmenter]")
{
  Segmenter used;
  used.onThreshold = 1.0;
  used.offThreshold = 0.5;
  used.minActiveSamples = 2;
  used.minSilentSamples = 2;

  // One complete phrase, then leave a second one running with a pending dip.
  const double driveValues[] = {2.0, 2.0, 0.0, 0.0, 2.0, 2.0, 0.0};
  for(int i = 0; i < 7; ++i)
  {
    used.update(driveValues[i], 100L * i);
  }
  REQUIRE(used.active == true);
  REQUIRE(used.count == 1);

  used.reset();
  CHECK(used.active == false);
  CHECK(used.onset == false);
  CHECK(used.offset == false);
  CHECK(used.duration == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.samples == 0);
  CHECK(used.count == 0);
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.minActiveSamples == 2);  // configuration kept

  // Without the reset the pending dip would end the old phrase on the first
  // quiet sample.
  Segmenter fresh;
  fresh.onThreshold = 1.0;
  fresh.offThreshold = 0.5;
  fresh.minActiveSamples = 2;
  fresh.minSilentSamples = 2;
  const double values[] = {0.0, 2.0, 2.0, 2.0, 0.0, 0.0};
  for(int i = 0; i < 6; ++i)
  {
    long t = 2000 + 25L * i;
    CHECK(used.update(values[i], t) == fresh.update(values[i], t));
    CHECK(used.onset == fresh.onset);
    CHECK(used.offset == fresh.offset);
    CHECK(used.samples == fresh.samples);
    CHECK(used.duration == Catch::Approx(fresh.duration).margin(1e-9));
  }
  CHECK(used.count == 1);
  CHECK(used.duration == Catch::Approx(75.0).margin(1e-9));
}
