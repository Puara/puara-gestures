#include "test_helpers.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

using namespace puara_gestures;

TEST_CASE("Jab fires once per jab, with its direction and strength", "[descriptors][jab]")
{
  Jab jab;
  jab.threshold = 2.5;

  CHECK(jab.update(1.0, 0) == Catch::Approx(0.0));
  CHECK(jab.update(1.0, 80) == Catch::Approx(0.0));
  CHECK_FALSE(jab.trigger);
  CHECK(jab.count == 0);
  CHECK(jab.direction == 0);

  // A swing up from rest: the sample that crosses the threshold is the new maximum.
  CHECK(jab.update(4.0, 160) == Catch::Approx(3.0));
  CHECK(jab.trigger);
  CHECK(jab.direction == 1);
  CHECK(jab.count == 1);
  CHECK(jab.intensity == Catch::Approx(3.0));

  // The deceleration widens the range: same jab, no second trigger.
  CHECK(jab.update(-1.0, 240) == Catch::Approx(5.0));
  CHECK_FALSE(jab.trigger);
  CHECK(jab.count == 1);
  CHECK(jab.intensity == Catch::Approx(5.0));
}

TEST_CASE("Jab reads a swing down as direction -1, whatever the rest value", "[descriptors][jab]")
{
  Jab jab;
  jab.threshold = 1.5;

  // Gravity keeps this axis around 1 g at rest.
  jab.update(1.0, 0);
  jab.update(1.0, 80);
  jab.update(-1.0, 160);
  CHECK(jab.trigger);
  CHECK(jab.direction == -1);
  CHECK(jab.current_value() == Catch::Approx(-2.0));
}

TEST_CASE("Jab goes back to 0 and re-arms once the jab has left the window", "[descriptors][jab]")
{
  Jab jab;
  jab.threshold = 2.0;
  jab.window(3);
  CHECK(jab.window() == 3);

  jab.update(0.0, 0);
  jab.update(3.0, 80);
  REQUIRE(jab.trigger);

  // The window still holds the spike.
  jab.update(0.0, 160);
  CHECK(jab.current_value() == Catch::Approx(3.0));
  jab.update(0.0, 240);
  CHECK(jab.current_value() == Catch::Approx(3.0));

  // Three rest samples: the spike is gone, the value falls to 0 and the
  // detector re-arms, while the last jab's direction and intensity are kept.
  jab.update(0.0, 320);
  CHECK(jab.current_value() == Catch::Approx(0.0));
  CHECK(jab.direction == 1);
  CHECK(jab.intensity == Catch::Approx(3.0));

  // A second identical jab triggers again.
  jab.update(3.0, 400);
  CHECK(jab.trigger);
  CHECK(jab.count == 2);
}

TEST_CASE("Jab waits minInterval before re-arming", "[descriptors][jab]")
{
  Jab jab;
  jab.threshold = 2.0;
  jab.window(2);
  jab.minInterval = 500;

  jab.update(0.0, 0);
  jab.update(3.0, 100);
  REQUIRE(jab.count == 1);
  jab.update(0.0, 200);
  jab.update(0.0, 300);
  CHECK(jab.current_value() == Catch::Approx(0.0));

  // The range is back under the threshold, but 500 ms have not passed.
  jab.update(3.0, 400);
  CHECK_FALSE(jab.trigger);
  CHECK(jab.count == 1);

  jab.update(0.0, 500);
  jab.update(0.0, 600);
  jab.update(3.0, 700);
  CHECK(jab.trigger);
  CHECK(jab.count == 2);
}

TEST_CASE("Jab ignores a jab that came during minInterval", "[descriptors][jab]")
{
  Jab jab;
  jab.threshold = 2.0;
  jab.window(4);
  jab.minInterval = 500;

  jab.update(0.0, 0);
  jab.update(3.0, 100);
  REQUIRE(jab.count == 1);
  for(long t = 200; t <= 500; t += 100)
    jab.update(0.0, t);
  CHECK(jab.current_value() == Catch::Approx(0.0));

  // A second jab inside the 500 ms is ignored.
  jab.update(3.0, 550);
  CHECK_FALSE(jab.trigger);

  // The interval ends while that jab is still in the window. Only rest
  // samples follow, so nothing may fire.
  for(long t = 600; t <= 900; t += 50)
  {
    jab.update(0.0, t);
    CHECK_FALSE(jab.trigger);
    CHECK(jab.current_value() == Catch::Approx(0.0));
  }
  CHECK(jab.count == 1);
  CHECK(jab.direction == 1);

  // The window is quiet again, and the next jab fires.
  jab.update(3.0, 950);
  CHECK(jab.trigger);
  CHECK(jab.direction == 1);
  CHECK(jab.count == 2);
}

TEST_CASE("Jab reset clears the outputs and the window", "[descriptors][jab]")
{
  Jab jab;
  jab.threshold = 2.0;
  jab.update(0.0, 0);
  jab.update(3.0, 80);
  REQUIRE(jab.count == 1);

  jab.reset();
  CHECK(jab.count == 0);
  CHECK(jab.direction == 0);
  CHECK(jab.intensity == Catch::Approx(0.0));
  CHECK(jab.current_value() == Catch::Approx(0.0));

  // The window was cleared: one sample alone has no range.
  jab.update(3.0, 160);
  CHECK_FALSE(jab.trigger);
}

TEST_CASE("Jab follows a tied variable", "[descriptors][jab]")
{
  Coord1D tiedData{0.0};
  Jab tiedJab(&tiedData);
  tiedJab.threshold = 1.0;
  CHECK(tiedJab.update() == 1);
  tiedData.x = 4.0;
  tiedJab.update();
  CHECK(tiedJab.trigger);
  CHECK(tiedJab.current_value() == Catch::Approx(4.0));

  Jab untied;
  CHECK(untied.update() == 0);
}

TEST_CASE("Jab2D and Jab3D name the axis that jabbed hardest", "[descriptors][jab]")
{
  Jab2D jab2d;
  jab2d.threshold(1.0);
  jab2d.update(Coord2D{0.0, 0.0}, 0);
  jab2d.update(Coord2D{3.0, -1.5}, 80);
  CHECK(jab2d.triggered());
  CHECK(jab2d.strongest() == 0);
  auto values2d = jab2d.current_value();
  CHECK(values2d.x == Catch::Approx(3.0));
  CHECK(values2d.y == Catch::Approx(-1.5));

  Jab3D jab3d;
  jab3d.threshold(2.0);
  jab3d.window(4);
  jab3d.minInterval(0);
  jab3d.update(Coord3D{0.0, 0.0, 1.0}, 0);
  jab3d.update(Coord3D{0.5, 0.0, 1.0}, 80);
  CHECK_FALSE(jab3d.triggered());
  CHECK(jab3d.strongest() == -1);

  // A jab out along Y that also shakes Z a little.
  jab3d.update(Coord3D{0.5, 3.0, -1.2}, 160);
  CHECK(jab3d.triggered());
  CHECK(jab3d.strongest() == 1);
  CHECK(jab3d.y.direction == 1);
  CHECK(jab3d.z.direction == -1);

  auto values3d = jab3d.current_value();
  CHECK(values3d.x == Catch::Approx(0.0));
  CHECK(values3d.y == Catch::Approx(3.0));
  CHECK(values3d.z == Catch::Approx(-2.2));

  jab3d.reset();
  CHECK(jab3d.x.count + jab3d.y.count + jab3d.z.count == 0);
}

TEST_CASE("Jab3D on recorded IMU data fires one trigger per jab", "[descriptors][jab]")
{
  rapidcsv::Document doc(getTestDataPath("imu_data_jab_shake.csv").string());
  const size_t rows = doc.GetRowCount();
  REQUIRE(rows > 100);

  // The recording is in m/s^2, about 10 samples per second.
  Jab3D jab3d;
  jab3d.threshold(10.0);
  jab3d.window(5);

  unsigned int triggers = 0;
  for(size_t row = 0; row < rows; row++)
  {
    const Coord3D accel{
        readCsvDouble(doc, "accl_x", row), readCsvDouble(doc, "accl_y", row),
        readCsvDouble(doc, "accl_z", row)};
    jab3d.update(accel, static_cast<long>(readCsvDouble(doc, "timestamp", row)));

    for(const Jab* axis : {&jab3d.x, &jab3d.y, &jab3d.z})
    {
      if(axis->trigger)
      {
        triggers++;
        CHECK((axis->direction == 1 || axis->direction == -1));
        CHECK(axis->current_value() == Catch::Approx(axis->direction * axis->intensity));
      }
      if(axis->current_value() == 0.0)
        CHECK_FALSE(axis->trigger);
    }
  }

  // Every trigger was counted once, and the recording does contain jabs.
  CHECK(triggers == jab3d.x.count + jab3d.y.count + jab3d.z.count);
  CHECK(triggers > 0);
}

TEST_CASE("Jab2D and Jab3D report the magnitude of the jab", "[descriptors][jab]")
{
  puara_gestures::Jab2D jab2d;
  jab2d.threshold(1);
  CHECK(jab2d.magnitude() == 0.0);
  jab2d.update(0.0, 0.0);
  jab2d.update(3.0, -4.0);
  CHECK(jab2d.magnitude() == Catch::Approx(5.0).margin(1e-12));

  puara_gestures::Jab3D jab3d;
  jab3d.threshold(1);
  jab3d.update(0.0, 0.0, 0.0);
  jab3d.update(2.0, -3.0, 6.0);
  CHECK(jab3d.magnitude() == Catch::Approx(7.0).margin(1e-12));

  // An axis below the threshold keeps a value of 0 and adds nothing.
  puara_gestures::Jab3D oneAxis;
  oneAxis.threshold(1);
  oneAxis.update(0.0, 0.0, 0.0);
  oneAxis.update(0.0, 0.5, 4.0);
  CHECK(oneAxis.magnitude() == Catch::Approx(4.0).margin(1e-12));

  // Once the jab has left the window, the magnitude is back to 0.
  for(int i = 0; i < 10; i++)
    oneAxis.update(0.0, 0.0, 0.0);
  CHECK(oneAxis.magnitude() == 0.0);
}

TEST_CASE("Jab keeps a fractional threshold", "[descriptors][jab]")
{
  // A range of 1.2 stays below a threshold of 1.5. With an integer threshold
  // the 1.5 became 1 and the range counted as a jab.
  puara_gestures::Jab jab;
  jab.threshold = 1.5;
  jab.update(0.0);
  CHECK(jab.update(1.2) == 0.0);
  CHECK(jab.update(1.8) == Catch::Approx(1.8).margin(1e-12));

  puara_gestures::Jab2D jab2d;
  jab2d.threshold(1.5);
  jab2d.update(0.0, 0.0);
  jab2d.update(1.2, 1.2);
  CHECK(jab2d.magnitude() == 0.0);

  puara_gestures::Jab3D jab3d;
  jab3d.threshold(1.5);
  CHECK(jab3d.x.threshold == 1.5);
}
