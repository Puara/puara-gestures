#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

using namespace puara_gestures;

namespace
{
// The integrator leaks at most once per 10 ms by default. A frequency of 0
// leaks on every update, so the expected values do not depend on the clock.
struct SteppedBrush : Brush
{
  SteppedBrush() { integrator.frequency = 0; }
};

struct SteppedRub : Rub
{
  SteppedRub() { integrator.frequency = 0; }
};

// One stripe of movement, then 15 updates at rest (enough for the 10-update
// pause before the value decays).
template <typename Feature>
void stepThenRest(Feature& feature, double& position, double step)
{
  position += step;
  feature.update(position);
  for(int i = 0; i < 15; ++i)
    feature.update(position);
}
}

TEST_CASE("Brush decays the same way in both directions", "[descriptors][brushrub]")
{
  SteppedBrush up, down;
  SteppedRub rubDown;
  double upPosition = 0.0, downPosition = 20.0;

  // The first update only stores the starting position.
  up.update(upPosition);
  down.update(downPosition);
  rubDown.update(downPosition);

  for(int k = 0; k < 6; ++k)
  {
    upPosition += 1.0;
    downPosition -= 1.0;
    up.update(upPosition);
    down.update(downPosition);
    rubDown.update(downPosition);
    INFO("step " << k);
    CHECK(up.value > 0.0);
    CHECK(down.value == Catch::Approx(-up.value).margin(1e-12));
    CHECK(rubDown.value == Catch::Approx(up.value).margin(1e-12));

    for(int i = 0; i < 15; ++i)
    {
      up.update(upPosition);
      down.update(downPosition);
      rubDown.update(downPosition);
    }
    CHECK(down.value == Catch::Approx(-up.value).margin(1e-12));
  }
}

TEST_CASE("Brush::reset() clears the integrator history", "[descriptors][brushrub]")
{
  SteppedBrush brush;
  double position = 10.0;
  brush.update(position);
  stepThenRest(brush, position, -1.0);
  stepThenRest(brush, position, -1.0);

  brush.reset();
  CHECK(brush.value == 0.0);

  // After a reset, half a stripe of movement gives exactly 0.5 * 0.15.
  position += 0.5;
  brush.update(position);
  CHECK(brush.value == Catch::Approx(0.075).margin(1e-12));
}

TEST_CASE("BrushRubDetector updates both features from one input", "[descriptors][brushrub]")
{
  BrushRubDetector detector;
  detector.update(5.0);
  detector.update(5.4);
  CHECK(detector.brush.value > 0.0);
  CHECK(detector.rub.value == Catch::Approx(detector.brush.value).margin(1e-12));

  detector.update(5.0);
  CHECK(detector.rub.value > 0.0);
}
