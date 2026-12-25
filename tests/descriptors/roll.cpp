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
// Largest error of the roll over the samples, in degrees.
double worstError(Roll& roll, const std::vector<ImuSample>& samples)
{
  double worst = 0.0;
  for(const ImuSample& s : samples)
  {
    const double expected = std::atan2(s.up.z, s.up.y);
    const double error = roll.roll(s.accl, s.gyro, s.period) - expected;
    worst = std::max(worst, std::fabs(std::remainder(error, 2.0 * pi)) / deg);
  }
  return worst;
}
}

TEST_CASE("Roll reads the angle of a resting device from the first sample",
          "[descriptors][roll]")
{
  for(double angle : {-150.0, -60.0, 0.0, 30.0, 90.0, 170.0})
  {
    CAPTURE(angle);
    const Coord3D accl{0.0, std::cos(angle * deg), std::sin(angle * deg)};
    Roll roll;
    CHECK(roll.roll(accl, {}, 0.0) / deg == Catch::Approx(angle).margin(1e-6));
    CHECK(roll.roll(accl, {}, 0.01) / deg == Catch::Approx(angle).margin(1e-6));

    // Tilt_Roll measures the same angle.
    Tilt_Roll simple;
    simple.update(accl);
    CHECK(simple.current_roll_value() / deg == Catch::Approx(angle).margin(1e-6));
  }
}

TEST_CASE("Roll follows a fast motion", "[descriptors][roll]")
{
  const auto samples = simulateImu(waving, 20.0);
  Roll roll;
  CHECK(worstError(roll, samples) < 0.05);
}

TEST_CASE("Roll learns the bias of the gyroscope", "[descriptors][roll]")
{
  auto samples = simulateImu(waving, 60.0);
  for(ImuSample& s : samples)
  {
    s.gyro = add(s.gyro, {7.4, 3.2, -1.9});
  }
  Roll roll;
  const auto settled = samples.begin() + 4000;
  worstError(roll, {samples.begin(), settled});
  CHECK(worstError(roll, {settled, samples.end()}) < 1.0);
}

TEST_CASE("Roll follows a recorded device", "[descriptors][roll]")
{
  // A resting device whose gyroscope reads up to 8 degrees per second.
  Roll resting;
  CHECK(worstError(resting, recordedImu("imu_data_roll.csv")) < 4.0);

  // A hand that turns the device by about 20 degrees.
  Roll moving;
  CHECK(worstError(moving, recordedImu("imu_data_tilt.csv")) < 8.0);
}

TEST_CASE("Roll ignores the magnetometer", "[descriptors][roll]")
{
  Roll with, without;
  for(const ImuSample& s : simulateImu(waving, 2.0))
  {
    const double expected = without.roll(s.accl, s.gyro, s.period);
    CHECK(with.roll(s.accl, s.gyro, {5.0, -3.0, 1.0}, s.period) == expected);
  }
}

TEST_CASE("Roll takes the first sample as it is", "[descriptors][roll]")
{
  // The gyroscope describes the time before the sample, which has no meaning
  // for the first one.
  Roll roll;
  CHECK(roll.roll({0.0, 1.0, 0.0}, {90.0, 0.0, 0.0}, 0.1)
        == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Roll finds the angle again after a pause", "[descriptors][roll]")
{
  for(double pause : {0.2, 0.3, 1.0, 60.0})
  {
    CAPTURE(pause);
    auto samples = simulateImu(waving, 20.0);
    // The samples in the middle never arrive, and the next one tells the time
    // since the last one that did.
    const auto from = samples.begin() + 1000;
    samples.erase(from, from + 500);
    samples[1000].period = pause;

    Roll roll;
    for(std::size_t i = 0; i < samples.size(); ++i)
    {
      const ImuSample& s = samples[i];
      const double angle = roll.roll(s.accl, s.gyro, s.period);
      if(i > 1000 && pause > 0.25)
      {
        CHECK(std::fabs(std::remainder(angle - std::atan2(s.up.z, s.up.y), 2.0 * pi))
              < 0.5 * deg);
      }
    }
  }
}

TEST_CASE("Roll waits for an accelerometer reading, and reset() starts again",
          "[descriptors][roll]")
{
  Roll roll;
  CHECK(std::isfinite(roll.roll({}, {}, 0.01)));
  CHECK(roll.roll({0.0, 1.0, 0.0}, {}, 0.01) == Catch::Approx(0.0).margin(1e-9));

  roll.unwrap(3.0);
  roll.unwrap(-3.0);
  roll.smooth(100.0);
  roll.reset();
  CHECK(roll.roll({0.0, 0.0, 1.0}, {}, 0.01) == Catch::Approx(pi / 2.0));
  CHECK(roll.unwrap(-3.0) == Catch::Approx(-3.0));
  CHECK(roll.smooth(1.0) == Catch::Approx(1.0));
}
