#include "imu_motion.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <algorithm>
#include <cmath>

using namespace puara_gestures;
using namespace puara_gestures::rotation_math;

namespace
{
// Largest error of the tilt over the samples, in degrees.
double worstError(Tilt& tilt, const std::vector<ImuSample>& samples)
{
  double worst = 0.0;
  for(const ImuSample& s : samples)
  {
    const double error = tilt.tilt(s.accl, s.gyro, s.period) - std::asin(s.up.x);
    worst = std::max(worst, std::fabs(error) / deg);
  }
  return worst;
}
}

TEST_CASE("Tilt reads the angle of a resting device from the first sample",
          "[descriptors][tilt]")
{
  for(double angle : {-90.0, -30.0, 0.0, 30.0, 60.0, 90.0})
  {
    CAPTURE(angle);
    const Coord3D accl{std::sin(angle * deg), 0.0, std::cos(angle * deg)};
    Tilt tilt;
    CHECK(tilt.tilt(accl, {}, 0.0) / deg == Catch::Approx(angle).margin(1e-6));
    CHECK(tilt.tilt(accl, {}, 0.01) / deg == Catch::Approx(angle).margin(1e-6));

    // Tilt_Roll measures the same angle.
    Tilt_Roll simple;
    simple.update(accl);
    CHECK(simple.current_tilt_value() / deg == Catch::Approx(angle).margin(1e-6));
  }
}

TEST_CASE("Tilt follows a fast motion", "[descriptors][tilt]")
{
  const auto samples = simulateImu(waving, 20.0);
  Tilt tilt;
  CHECK(worstError(tilt, samples) < 0.05);
}

TEST_CASE("Tilt keeps its angle through accelerations of the hand",
          "[descriptors][tilt]")
{
  // The device stays level while the hand shakes it by 0.5 g at 3 Hz. The
  // accelerometer alone reads up to 27 degrees.
  Tilt tilt;
  double worst = 0.0;
  for(int i = 0; i < 1000; ++i)
  {
    const Coord3D accl{0.5 * std::sin(2.0 * pi * 3.0 * i * 0.01), 0.0, 1.0};
    worst = std::max(worst, std::fabs(tilt.tilt(accl, {}, 0.01)) / deg);
  }
  CHECK(worst < 6.0);
}

TEST_CASE("Tilt follows a recorded device", "[descriptors][tilt]")
{
  Tilt resting;
  CHECK(worstError(resting, recordedImu("imu_data_roll.csv")) < 4.0);
  Tilt moving;
  CHECK(worstError(moving, recordedImu("imu_data_tilt.csv")) < 8.0);
}

TEST_CASE("Tilt ignores the magnetometer, and reset() starts again",
          "[descriptors][tilt]")
{
  Tilt with, without;
  for(const ImuSample& s : simulateImu(waving, 2.0))
  {
    const double expected = without.tilt(s.accl, s.gyro, s.period);
    CHECK(with.tilt(s.accl, s.gyro, {5.0, -3.0, 1.0}, s.period) == expected);
  }

  with.smooth(100.0);
  with.reset();
  CHECK(with.tilt({1.0, 0.0, 0.0}, {}, 0.01) == Catch::Approx(pi / 2.0));
  CHECK(with.smooth(1.0) == Catch::Approx(1.0));
}
