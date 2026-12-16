#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <cmath>

#include <algorithm>
#include <deque>
#include <random>
#include <utility>
#include <vector>

using namespace puara_gestures;

namespace
{
using Signal = std::vector<std::pair<long, double>>;

// Linear segments between {time, value} points, sampled every `step` ms.
Signal sampled(const Signal& points, long step)
{
  Signal out;
  std::size_t segment = 0;
  for(long t = points.front().first; t <= points.back().first; t += step)
  {
    while(segment + 2 < points.size() && t > points[segment + 1].first)
      segment++;
    const auto [t0, v0] = points[segment];
    const auto [t1, v1] = points[segment + 1];
    out.push_back(
        {t,
         v0 + (v1 - v0) * static_cast<double>(t - t0) / static_cast<double>(t1 - t0)});
  }
  return out;
}

struct Event
{
  long time;
  int direction;
};

template <typename Detector>
std::vector<Event> run(Detector& detector, const Signal& signal)
{
  std::vector<Event> events;
  for(const auto& [t, v] : signal)
  {
    detector.update(v, t);
    if(detector.trigger)
      events.push_back({t, detector.direction});
  }
  return events;
}
}

TEST_CASE(
    "Sweep fires once per movement, with its direction and size", "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 50.0;
  sweep.windowMs = 500;

  CHECK(sweep.update(80.0, 0) == Catch::Approx(0.0));
  CHECK(sweep.update(80.0, 100) == Catch::Approx(0.0));
  CHECK(sweep.direction == 0);

  CHECK(sweep.update(50.0, 200) == Catch::Approx(0.0));
  CHECK_FALSE(sweep.trigger);

  CHECK(sweep.update(20.0, 300) == Catch::Approx(-60.0));
  CHECK(sweep.trigger);
  CHECK(sweep.direction == -1);
  CHECK(sweep.count == 1);
  CHECK(sweep.intensity == Catch::Approx(60.0));

  // The same movement goes on: no second trigger, and the size follows.
  CHECK(sweep.update(-10.0, 400) == Catch::Approx(-90.0));
  CHECK_FALSE(sweep.trigger);
  CHECK(sweep.count == 1);
  CHECK(sweep.intensity == Catch::Approx(90.0));

  // The arm stays down. At 700 ms the window still holds 50 (read at 200 ms),
  // at 800 ms it holds 20 at most: the sweep is over and its size is kept.
  CHECK(sweep.update(-10.0, 700) == Catch::Approx(-60.0));
  CHECK(sweep.update(-10.0, 800) == Catch::Approx(-30.0));
  CHECK(sweep.update(-10.0, 900) == Catch::Approx(0.0));
  CHECK(sweep.direction == -1);
  CHECK(sweep.intensity == Catch::Approx(90.0));

  CHECK(sweep.update(60.0, 1000) == Catch::Approx(70.0));
  CHECK(sweep.trigger);
  CHECK(sweep.direction == 1);
  CHECK(sweep.count == 2);
}

TEST_CASE("Sweep ignores a movement slower than its window", "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 54.0;
  sweep.windowMs = 600;

  // 90 degrees in 3 s is 18 degrees per window.
  CHECK(run(sweep, sampled({{0, 80.0}, {3000, -10.0}, {4000, -10.0}}, 20)).empty());

  sweep.reset();
  const auto fast
      = run(sweep, sampled({{0, 80.0}, {500, 80.0}, {800, -10.0}, {2000, -10.0}}, 20));
  REQUIRE(fast.size() == 1);
  CHECK(fast[0].direction == -1);
  // 54 degrees at 300 degrees per second: 180 ms after the arm starts to fall.
  CHECK(fast[0].time == 700);
}

TEST_CASE(
    "Sweep detects a drop right after a raise, where Jab does not",
    "[descriptors][sweep]")
{
  // Raised in 300 ms, held for 200 ms, dropped in 300 ms, at 12.5 readings per second.
  const Signal elevation = sampled(
      {{0, 0.0}, {800, 0.0}, {1100, 90.0}, {1300, 90.0}, {1600, 0.0}, {3200, 0.0}}, 80);

  Sweep both;
  both.threshold = 54.0;
  both.windowMs = 600;
  const auto events = run(both, elevation);
  REQUIRE(events.size() == 2);
  CHECK(events[0].direction == 1);
  CHECK(events[1].direction == -1);
  CHECK(events[1].time > 1300);
  CHECK(events[1].time <= 1600);

  Sweep down = both;
  down.reset();
  down.watch = Sweep::Down;
  down.minInterval = 1500;
  const auto drops = run(down, elevation);
  REQUIRE(drops.size() == 1);
  CHECK(drops[0].time == events[1].time);

  // Jab fires on the raise, then its window stays above the threshold until
  // after the drop.
  Jab jab;
  jab.threshold = 54.0;
  jab.window(8);
  const auto jabs = run(jab, elevation);
  REQUIRE(jabs.size() == 1);
  CHECK(jabs[0].direction == 1);
}

TEST_CASE("Sweep reports only the watched direction", "[descriptors][sweep]")
{
  const Signal upThenDown
      = sampled({{0, 0.0}, {200, 10.0}, {1200, 10.0}, {1400, 0.0}, {2400, 0.0}}, 20);

  Sweep up;
  up.threshold = 5.0;
  up.watch = Sweep::Up;
  const auto rises = run(up, upThenDown);
  REQUIRE(rises.size() == 1);
  CHECK(rises[0].direction == 1);

  Sweep down;
  down.threshold = 5.0;
  down.watch = Sweep::Down;
  const auto falls = run(down, upThenDown);
  REQUIRE(falls.size() == 1);
  CHECK(falls[0].direction == -1);
  CHECK(falls[0].time > 1200);
}

TEST_CASE(
    "Sweep ignores a movement that starts during minInterval", "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 5.0;
  sweep.windowMs = 500;
  sweep.minInterval = 1000;

  // Up at 100 ms, down at 900 ms (inside the interval), still down when the
  // interval ends at 1100 ms: nothing may fire late.
  const auto early = run(
      sweep, {{0, 0.0},
              {100, 10.0},
              {700, 10.0},
              {900, 0.0},
              {1100, 0.0},
              {1200, 0.0},
              {1500, 0.0}});
  REQUIRE(early.size() == 1);
  CHECK(early[0].time == 100);

  const auto late = run(sweep, {{1600, 10.0}});
  REQUIRE(late.size() == 1);
  CHECK(late[0].direction == 1);

  // Exactly minInterval after the last trigger is enough.
  const auto next = run(sweep, {{2500, 10.0}, {2599, 10.0}, {2600, 0.0}});
  REQUIRE(next.size() == 1);
  CHECK(next[0].time == 2600);
}

TEST_CASE(
    "Sweep does not repeat when the change hovers around the threshold",
    "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 10.0;
  sweep.windowMs = 1000;

  sweep.update(0.0, 0);
  for(long t = 20; t <= 800; t += 20)
    sweep.update((t / 20) % 2 == 0 ? 9.5 : 10.5, t);
  CHECK(sweep.count == 1);
  CHECK(sweep.intensity == Catch::Approx(10.5));
}

TEST_CASE("Sweep low-pass filters the data with a time constant", "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 100.0;
  sweep.smoothMs = 120;

  sweep.update(0.0, 0);
  sweep.update(10.0, 120);
  CHECK(sweep.smoothed == Catch::Approx(10.0 * (1.0 - std::exp(-1.0))));

  // The filter follows the time of the samples: many short steps and one long
  // step reach the same value.
  Sweep fine;
  fine.threshold = 100.0;
  fine.smoothMs = 120;
  fine.update(0.0, 0);
  for(long t = 1; t <= 120; t++)
    fine.update(10.0, t);
  CHECK(fine.smoothed == Catch::Approx(sweep.smoothed));

  // A single outlier of 12 is under the threshold once filtered.
  Sweep filtered;
  filtered.threshold = 10.0;
  filtered.smoothMs = 120;
  Sweep raw;
  raw.threshold = 10.0;
  const Signal spike{{0, 0.0}, {20, 0.0}, {40, 12.0}, {60, 0.0}, {80, 0.0}};
  CHECK(run(filtered, spike).empty());
  CHECK(run(raw, spike).size() == 2);
}

TEST_CASE(
    "Sweep gives the same events when the loop repeats the last reading",
    "[descriptors][sweep]")
{
  const Signal elevation = sampled(
      {{0, 80.0}, {800, 80.0}, {1100, -10.0}, {2400, -10.0}, {2640, 80.0}, {4000, 80.0}},
      80);

  Sweep perReading;
  perReading.threshold = 54.0;
  perReading.windowMs = 600;
  Sweep perLoop = perReading;

  Signal held;
  for(std::size_t i = 0; i + 1 < elevation.size(); i++)
    for(long t = elevation[i].first; t < elevation[i + 1].first; t++)
      held.push_back({t, elevation[i].second});

  const auto a = run(perReading, elevation);
  const auto b = run(perLoop, held);
  REQUIRE(a.size() == 2);
  REQUIRE(b.size() == a.size());
  for(std::size_t i = 0; i < a.size(); i++)
  {
    CHECK(a[i].time == b[i].time);
    CHECK(a[i].direction == b[i].direction);
  }
}

TEST_CASE("Sweep measures the change over its time window", "[descriptors][sweep]")
{
  // Readings at least one slice apart, so the window holds each of them.
  std::mt19937 rng(7);
  std::uniform_real_distribution<double> step(-4.0, 4.0);
  std::uniform_int_distribution<long> gap(20, 140);

  Sweep sweep;
  sweep.threshold = 10.0;
  sweep.windowMs = 600;

  std::deque<std::pair<long, double>> window;
  double value = 0.0;
  long t = 0;
  for(int i = 0; i < 5000; i++)
  {
    t += gap(rng);
    value += step(rng);
    window.push_back({t, value});
    while(window.size() > 1 && t - window[1].first >= 600)
      window.pop_front();

    double low = value;
    double high = value;
    for(const auto& reading : window)
    {
      low = std::min(low, reading.second);
      high = std::max(high, reading.second);
    }

    const double result = sweep.update(value, t);
    if(result > 0.0)
      REQUIRE(result == Catch::Approx(value - low));
    else if(result < 0.0)
      REQUIRE(result == Catch::Approx(value - high));
    if(value - low > 10.0 && sweep.direction == 1)
      REQUIRE(result > 0.0);
    if(high - value > 10.0 && sweep.direction == -1)
      REQUIRE(result < 0.0);
  }
  CHECK(sweep.count > 50);
}

TEST_CASE("Sweep holds a reading until the next one", "[descriptors][sweep]")
{
  // A fader that sends a value only when it moves, at rest for 5 s.
  Sweep sweep;
  sweep.threshold = 0.5;
  sweep.windowMs = 300;

  sweep.update(0.0, 0);
  CHECK(sweep.update(1.0, 5000) == Catch::Approx(1.0));
  CHECK(sweep.trigger);
  CHECK(sweep.direction == 1);

  // The slow version of the same movement stays under the threshold.
  sweep.reset();
  const auto slow
      = run(sweep, {{0, 0.0}, {5000, 0.2}, {5200, 0.4}, {5400, 0.6}, {5600, 0.8}});
  CHECK(slow.empty());
}

TEST_CASE("Sweep keeps its window at a high sample rate", "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 10.0;
  sweep.windowMs = 600;

  // 1 kHz, 20 units per second: 12 per window crosses, 15 units per second
  // (9 per window) does not.
  CHECK(run(sweep, sampled({{0, 0.0}, {3000, 45.0}}, 1)).empty());
  sweep.reset();
  const auto events = run(sweep, sampled({{0, 0.0}, {3000, 60.0}}, 1));
  REQUIRE(events.size() == 1);
  CHECK(events[0].time == 501);
}

TEST_CASE("Sweep starts again when the time goes back", "[descriptors][sweep]")
{
  Sweep sweep;
  sweep.threshold = 5.0;
  sweep.windowMs = 500;
  sweep.minInterval = 10000;

  sweep.update(0.0, 5000);
  sweep.update(10.0, 5100);
  REQUIRE(sweep.count == 1);

  // The transport loops. The jump between the last reading before it and the
  // first one after it is no movement.
  CHECK(sweep.update(0.0, 0) == Catch::Approx(0.0));
  CHECK_FALSE(sweep.trigger);
  sweep.update(10.0, 100);
  CHECK(sweep.trigger);
  CHECK(sweep.count == 2);
}

TEST_CASE("Sweep ties external data and takes Coord1D", "[descriptors][sweep]")
{
  double value = 0.0;
  Sweep tied(&value);
  tied.threshold = 5.0;
  CHECK(tied.update() == 1);
  value = 10.0;
  CHECK(tied.update() == 1);
  CHECK(tied.trigger);
  CHECK(tied.current_value() == Catch::Approx(10.0));

  Coord1D coord{0.0};
  Sweep tiedCoord(&coord);
  tiedCoord.threshold = 5.0;
  CHECK(tiedCoord.update() == 1);
  coord.x = -10.0;
  CHECK(tiedCoord.update() == 1);
  CHECK(tiedCoord.current_value() == Catch::Approx(-10.0));

  Sweep later;
  CHECK(later.update() == 0);
  CHECK(later.tie(&value) == 1);
  CHECK(later.update() == 1);
  CHECK(later.smoothed == Catch::Approx(10.0));
  CHECK(later.tie(&coord) == 1);
  CHECK(later.update() == 1);
  CHECK(later.smoothed == Catch::Approx(-10.0));

  Sweep direct;
  direct.threshold = 5.0;
  CHECK(direct.update(Coord1D{0.0}) == Catch::Approx(0.0));
  CHECK(direct.update(Coord1D{6.0}) == Catch::Approx(6.0));
}

TEST_CASE("Sweep reset() behaves like a fresh detector", "[descriptors][sweep]")
{
  Sweep used;
  used.threshold = 5.0;
  used.windowMs = 500;
  used.smoothMs = 50;
  used.minInterval = 1000;
  Sweep fresh = used;

  used.update(0.0, 0);
  used.update(40.0, 100);
  REQUIRE(used.count == 1);

  used.reset();
  CHECK_FALSE(used.trigger);
  CHECK(used.direction == 0);
  CHECK(used.intensity == Catch::Approx(0.0));
  CHECK(used.count == 0);
  CHECK(used.current_value() == Catch::Approx(0.0));
  CHECK(used.minInterval == 1000);

  for(const auto& [t, v] :
      Signal{{200, 40.0}, {300, 0.0}, {400, 0.0}, {1400, 40.0}, {1500, 40.0}})
  {
    CHECK(used.update(v, t) == Catch::Approx(fresh.update(v, t)));
    CHECK(used.trigger == fresh.trigger);
    CHECK(used.count == fresh.count);
  }
  CHECK(used.count == 2);
}
