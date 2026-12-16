#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <cmath>

using namespace puara_gestures;

TEST_CASE("Stillness detects still onset and motion resume", "[descriptors][stillness]")
{
  Stillness stillness;
  stillness.threshold = 0.1;
  stillness.settleTime = 1000;  // long, so `settled` stays false in this test

  // Moving: not still.
  CHECK(stillness.update(1.0) == 0);
  CHECK(stillness.still == false);

  // Drops below threshold: stillness begins.
  CHECK(stillness.update(0.05) == 1);
  CHECK(stillness.still == true);
  CHECK(stillness.onset == true);
  CHECK(stillness.moved == false);

  // Continues still: no repeated onset.
  stillness.update(0.02);
  CHECK(stillness.still == true);
  CHECK(stillness.onset == false);

  // Motion resumes.
  stillness.update(2.0);
  CHECK(stillness.still == false);
  CHECK(stillness.moved == true);
  CHECK(stillness.stillTime == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Stillness flags settled after the settle time", "[descriptors][stillness]")
{
  Stillness stillness;
  stillness.threshold = 0.1;
  stillness.settleTime = 20;  // ms

  stillness.update(0.0, 1000);  // still onset
  CHECK(stillness.still == true);
  CHECK(stillness.onset == true);
  CHECK(stillness.settled == false);
  CHECK(stillness.stillTime == Catch::Approx(0.0).margin(1e-9));

  // One millisecond short of the settle time.
  stillness.update(0.0, 1019);
  CHECK(stillness.settled == false);
  CHECK(stillness.stillTime == Catch::Approx(19.0).margin(1e-9));

  // Exactly the settle time.
  stillness.update(0.0, 1020);
  CHECK(stillness.settled == true);
  CHECK(stillness.stillTime == Catch::Approx(20.0).margin(1e-9));

  // Motion clears both.
  stillness.update(0.5, 1030);
  CHECK(stillness.moved == true);
  CHECK(stillness.settled == false);
  CHECK(stillness.stillTime == Catch::Approx(0.0).margin(1e-9));

  // The next stillness is timed from its own start. Negative activity counts
  // by its magnitude.
  stillness.update(-0.05, 1100);
  CHECK(stillness.onset == true);
  stillness.update(0.05, 1115);
  CHECK(stillness.settled == false);
  CHECK(stillness.stillTime == Catch::Approx(15.0).margin(1e-9));
  stillness.update(-0.1, 1125);
  CHECK(stillness.settled == true);
  CHECK(stillness.stillTime == Catch::Approx(25.0).margin(1e-9));
}

TEST_CASE("Stillness ties external data", "[descriptors][stillness]")
{
  double activity = 0.0;
  Stillness stillness;
  stillness.threshold = 0.1;
  CHECK(stillness.tie(&activity) == 1);

  activity = 0.0;
  CHECK(stillness.update() == 1);
  CHECK(stillness.still == true);

  Stillness untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Stillness takes Coord1D input, Coord1D ties and a tied constructor",
          "[descriptors][stillness]")
{
  Stillness direct;
  direct.threshold = 0.1;
  CHECK(direct.update(Coord1D{1.0}) == 0);
  CHECK(direct.current_value() == Catch::Approx(0.0).margin(1e-9));
  CHECK(direct.update(Coord1D{0.0}) == 1);
  CHECK(direct.current_value() == Catch::Approx(1.0).margin(1e-9));

  Coord1D reading{0.0};
  Stillness tiedCoord;
  tiedCoord.threshold = 0.1;
  CHECK(tiedCoord.tie(&reading) == 1);
  CHECK(tiedCoord.update() == 1);
  reading.x = 1.0;
  CHECK(tiedCoord.update() == 0);
  CHECK(tiedCoord.moved == true);

  double activity = 1.0;
  Stillness tied(&activity);
  tied.threshold = 0.1;
  CHECK(tied.update() == 0);
  activity = 0.0;
  CHECK(tied.update() == 1);
  CHECK(tied.onset == true);
}

TEST_CASE("Stillness reset() behaves like a fresh detector", "[descriptors][stillness]")
{
  Stillness used;
  used.threshold = 0.1;
  used.settleTime = 50;

  // Leave the detector settled.
  used.update(0.0, 0);
  used.update(0.0, 80);
  REQUIRE(used.settled == true);

  used.reset();
  CHECK(used.still == false);
  CHECK(used.settled == false);
  CHECK(used.onset == false);
  CHECK(used.moved == false);
  CHECK(used.stillTime == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.settleTime == 50);  // configuration kept

  // Without the reset the first quiet sample would continue the old
  // stillness (no onset, already settled).
  Stillness fresh;
  fresh.threshold = 0.1;
  fresh.settleTime = 50;
  const double values[] = {0.0, 0.0, 0.0, 1.0};
  const long times[] = {1000, 1040, 1060, 1070};
  for(int i = 0; i < 4; ++i)
  {
    CHECK(used.update(values[i], times[i]) == fresh.update(values[i], times[i]));
    CHECK(used.onset == fresh.onset);
    CHECK(used.settled == fresh.settled);
    CHECK(used.moved == fresh.moved);
    CHECK(used.stillTime == Catch::Approx(fresh.stillTime).margin(1e-9));
  }
  CHECK(used.moved == true);
}
