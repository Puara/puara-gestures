#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <cmath>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Freefall detects the weightless window and landing",
          "[descriptors][freefall]")
{
  Freefall freefall;
  freefall.threshold = 0.3;

  // Resting at ~1 g: not falling.
  freefall.update(Coord3D{0.0, 0.0, 1.0});
  CHECK(freefall.freefall == false);
  CHECK(freefall.magnitude == Catch::Approx(1.0).margin(1e-9));

  // Near weightless: free-fall begins.
  freefall.update(Coord3D{0.1, 0.0, 0.1});
  CHECK(freefall.freefall == true);
  CHECK(freefall.onset == true);

  // Still falling: no repeated onset.
  freefall.update(Coord3D{0.0, 0.1, 0.0});
  CHECK(freefall.freefall == true);
  CHECK(freefall.onset == false);

  // Impact/catch: magnitude spikes, free-fall ends.
  freefall.update(Coord3D{0.0, 0.0, 3.0});
  CHECK(freefall.freefall == false);
  CHECK(freefall.landed == true);
  CHECK(freefall.fallTime == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Freefall accepts a pre-computed magnitude", "[descriptors][freefall]")
{
  Freefall freefall;
  freefall.threshold = 0.3;

  freefall.update(0.1);  // magnitude directly
  CHECK(freefall.freefall == true);
  CHECK(freefall.onset == true);
}

TEST_CASE("Freefall ties external acceleration", "[descriptors][freefall]")
{
  Coord3D accel{0.0, 0.0, 0.0};
  Freefall freefall;
  freefall.threshold = 0.3;
  CHECK(freefall.tie(&accel) == 1);

  CHECK(freefall.update() == 1);
  CHECK(freefall.freefall == true);  // magnitude 0 is weightless

  Freefall untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Freefall measures the fall time with explicit times",
          "[descriptors][freefall]")
{
  Freefall freefall;
  freefall.threshold = 0.3;

  // At rest (1 g) there is no fall and no fall time.
  freefall.update(Coord3D{0.0, 0.0, 1.0}, 1000);
  CHECK(freefall.freefall == false);
  CHECK(freefall.fallTime == Catch::Approx(0.0).margin(1e-9));

  // The drop starts at t = 1010 ms.
  freefall.update(Coord3D{0.0, 0.1, 0.0}, 1010);
  CHECK(freefall.onset == true);
  CHECK(freefall.fallTime == Catch::Approx(0.0).margin(1e-9));

  // The fall time grows with the time of each sample.
  freefall.update(0.05, 1060);
  CHECK(freefall.onset == false);
  CHECK(freefall.fallTime == Catch::Approx(50.0).margin(1e-9));

  // A magnitude equal to the threshold still counts as free-fall.
  freefall.update(0.3, 1250);
  CHECK(freefall.freefall == true);
  CHECK(freefall.fallTime == Catch::Approx(240.0).margin(1e-9));

  // Landing ends the fall at this sample: fallTime is the whole fall.
  freefall.update(Coord3D{0.0, 0.0, 2.5}, 1260);
  CHECK(freefall.landed == true);
  CHECK(freefall.fallTime == Catch::Approx(250.0).margin(1e-9));

  // At rest the length of the last fall stays readable.
  freefall.update(Coord3D{0.0, 0.0, 1.0}, 1500);
  CHECK(freefall.landed == false);
  CHECK(freefall.fallTime == Catch::Approx(250.0).margin(1e-9));

  // A second drop is timed from its own start.
  freefall.update(0.1, 2000);
  CHECK(freefall.onset == true);
  CHECK(freefall.fallTime == Catch::Approx(0.0).margin(1e-9));
  freefall.update(0.1, 2030);
  CHECK(freefall.fallTime == Catch::Approx(30.0).margin(1e-9));
}

TEST_CASE("Freefall tied constructor reports the state through update() and current_value()",
          "[descriptors][freefall]")
{
  Coord3D accel{0.0, 0.0, 1.0};
  Freefall freefall(&accel);
  freefall.threshold = 0.3;

  // At rest the tied update reports no free-fall.
  CHECK(freefall.update() == 0);
  CHECK(freefall.magnitude == Catch::Approx(1.0).margin(1e-9));
  CHECK(freefall.current_value() == Catch::Approx(0.0).margin(1e-9));

  accel = Coord3D{0.0, 0.0, 0.1};
  CHECK(freefall.update() == 1);
  CHECK(freefall.onset == true);
  CHECK(freefall.current_value() == Catch::Approx(1.0).margin(1e-9));
}

TEST_CASE("Freefall reset() behaves like a fresh detector", "[descriptors][freefall]")
{
  Freefall used;
  used.threshold = 0.2;

  // Leave the detector in the middle of a fall.
  used.update(0.1, 100);
  used.update(0.1, 180);
  REQUIRE(used.freefall == true);
  REQUIRE(used.fallTime == Catch::Approx(80.0).margin(1e-9));

  used.reset();
  CHECK(used.freefall == false);
  CHECK(used.onset == false);
  CHECK(used.landed == false);
  CHECK(used.fallTime == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.magnitude == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.current_value() == Catch::Approx(0.0).margin(1e-9));
  CHECK(used.threshold == Catch::Approx(0.2).margin(1e-9));  // configuration kept

  // From here on it matches a new detector fed the same samples. Without the
  // reset, the first sample would continue the old fall (no onset, 400 ms).
  Freefall fresh;
  fresh.threshold = 0.2;
  const double mags[] = {0.1, 0.1, 1.0, 0.0};
  const long times[] = {500, 530, 540, 600};
  for(int i = 0; i < 4; ++i)
  {
    used.update(mags[i], times[i]);
    fresh.update(mags[i], times[i]);
    CHECK(used.freefall == fresh.freefall);
    CHECK(used.onset == fresh.onset);
    CHECK(used.landed == fresh.landed);
    CHECK(used.fallTime == Catch::Approx(fresh.fallTime).margin(1e-9));
  }
  CHECK(used.update(0.1, 610) == fresh.update(0.1, 610));
}
