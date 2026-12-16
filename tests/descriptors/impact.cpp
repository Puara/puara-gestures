#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <cmath>

using namespace puara_gestures;

TEST_CASE("Impact detector fires once per strike and reports peak intensity",
          "[descriptors][impact]")
{
  Impact impact;
  impact.threshold = 2.0;
  impact.releaseThreshold = 1.0;
  impact.minInterval = 0;  // hysteresis-only: fully deterministic

  // Below threshold: no strike.
  impact.update(0.5);
  CHECK(impact.strike == false);
  CHECK(impact.count == 0);

  // Rising to threshold fires exactly one strike on the onset.
  impact.update(3.0);
  CHECK(impact.strike == true);
  CHECK(impact.count == 1);
  CHECK(impact.intensity == Catch::Approx(3.0).margin(1e-9));

  // Still above threshold: no re-trigger, but intensity tracks the peak.
  impact.update(4.0);
  CHECK(impact.strike == false);
  CHECK(impact.count == 1);
  CHECK(impact.intensity == Catch::Approx(4.0).margin(1e-9));

  impact.update(3.0);
  CHECK(impact.strike == false);
  CHECK(impact.intensity == Catch::Approx(4.0).margin(1e-9));  // peak held

  // Falling below releaseThreshold re-arms the detector.
  impact.update(0.5);
  CHECK(impact.strike == false);

  // Next spike fires a second strike.
  impact.update(5.0);
  CHECK(impact.strike == true);
  CHECK(impact.count == 2);
  CHECK(impact.intensity == Catch::Approx(5.0).margin(1e-9));
}

TEST_CASE("Impact detector honours the minInterval refractory window",
          "[descriptors][impact]")
{
  Impact impact;
  impact.threshold = 2.0;
  impact.releaseThreshold = 1.0;
  impact.minInterval = 50;  // ms

  impact.update(3.0, 1000);
  CHECK(impact.strike == true);
  CHECK(impact.count == 1);

  // Drops below release, but the refractory window has not elapsed: no re-arm.
  impact.update(0.0, 1010);
  impact.update(3.5, 1020);
  CHECK(impact.strike == false);
  CHECK(impact.count == 1);
  // A bounce inside the window still belongs to the first hit.
  CHECK(impact.intensity == Catch::Approx(3.5).margin(1e-9));

  // One millisecond before the end of the window the detector stays disarmed.
  impact.update(0.0, 1049);
  impact.update(3.0, 1049);
  CHECK(impact.strike == false);
  CHECK(impact.count == 1);

  // At exactly minInterval after the strike, a quiet sample re-arms it.
  impact.update(0.0, 1050);
  impact.update(3.0, 1051);
  CHECK(impact.strike == true);
  CHECK(impact.count == 2);
  CHECK(impact.intensity == Catch::Approx(3.0).margin(1e-9));
}

TEST_CASE("Impact detector needs a quiet sample after the refractory window",
          "[descriptors][impact]")
{
  Impact impact;
  impact.threshold = 2.0;
  impact.releaseThreshold = 1.0;
  impact.minInterval = 50;

  impact.update(3.0, 0);
  CHECK(impact.count == 1);

  // Long after the window, the input never fell below releaseThreshold, so
  // the hit is still in progress and does not fire again.
  impact.update(1.5, 200);
  impact.update(3.0, 300);
  CHECK(impact.strike == false);
  CHECK(impact.count == 1);

  impact.update(0.5, 310);
  impact.update(3.0, 320);
  CHECK(impact.strike == true);
  CHECK(impact.count == 2);
}

TEST_CASE("Impact detector ties external data", "[descriptors][impact]")
{
  double magnitude = 0.0;
  Impact impact;
  impact.threshold = 2.0;
  impact.releaseThreshold = 1.0;
  impact.minInterval = 0;
  CHECK(impact.tie(&magnitude) == 1);

  magnitude = 3.0;
  CHECK(impact.update() == 1);
  CHECK(impact.strike == true);
  CHECK(impact.count == 1);
  CHECK(impact.current_value() == Catch::Approx(3.0).margin(1e-9));

  Impact untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Impact detector takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][impact]")
{
  Impact direct;
  direct.threshold = 2.0;
  direct.releaseThreshold = 1.0;
  CHECK(direct.update(Coord1D{3.0}) == Catch::Approx(3.0).margin(1e-9));
  CHECK(direct.strike == true);

  Coord1D reading{0.0};
  Impact tiedCoord;
  tiedCoord.threshold = 2.0;
  tiedCoord.releaseThreshold = 1.0;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.strike == false);
  reading.x = 4.0;
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.strike == true);
  CHECK(tiedCoord.current_value() == Catch::Approx(4.0).margin(1e-9));

  double magnitude = 2.5;
  Impact tied(&magnitude);
  tied.threshold = 2.0;
  tied.releaseThreshold = 1.0;
  CHECK(tied.update() == 1);
  CHECK(tied.strike == true);
  CHECK(tied.count == 1);
  CHECK(tied.current_value() == Catch::Approx(2.5).margin(1e-9));
}

TEST_CASE("Impact detector reset() behaves like a fresh detector", "[descriptors][impact]")
{
  Impact used;
  used.threshold = 2.0;
  used.releaseThreshold = 1.0;
  used.minInterval = 50;

  // Leave the detector inside a hit, disarmed and inside its refractory window.
  used.update(3.0, 1000);
  used.update(4.0, 1010);
  REQUIRE(used.count == 1);

  used.reset();
  CHECK(used.strike == false);
  CHECK(used.intensity == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.count == 0);
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.minInterval == 50);  // configuration kept

  // Without the reset the next hit would be swallowed by the disarmed state.
  Impact fresh;
  fresh.threshold = 2.0;
  fresh.releaseThreshold = 1.0;
  fresh.minInterval = 50;
  const double values[] = {3.0, 5.0, 0.0, 0.0, 2.5};
  const long times[] = {1020, 1030, 1040, 1080, 1090};
  for(int i = 0; i < 5; ++i)
  {
    used.update(values[i], times[i]);
    fresh.update(values[i], times[i]);
    CHECK(used.strike == fresh.strike);
    CHECK(used.count == fresh.count);
    CHECK(used.intensity == Catch::Approx(fresh.intensity).margin(1e-9));
  }
  CHECK(used.count == 2);
}
