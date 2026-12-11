#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

using namespace puara_gestures;

// Tap a discrete input at a fixed interval and release between taps, so each
// rising edge is one onset. The times are given explicitly, so the results do
// not depend on how precisely the test machine sleeps. Returns the time one
// interval after the last tap.
static long tapRhythm(Rhythm& rhythm, int taps, long intervalMs, long startMs = 0)
{
  long t = startMs;
  for(int i = 0; i < taps; ++i)
  {
    rhythm.update(1, t);
    rhythm.update(0, t + 2);
    t += intervalMs;
  }
  return t;
}

TEST_CASE("Rhythm descriptor extracts tempo, frequency, and beat position",
          "[descriptors][rhythm]")
{
  Rhythm rhythm;
  rhythm.timeSignatureNumerator = 4;

  // 50 ms between onsets -> 20 Hz onset rate, 1200 BPM beat.
  tapRhythm(rhythm, 6, 50);

  CHECK(rhythm.onsetCount == 6);
  CHECK(rhythm.interval == Catch::Approx(50.0));
  CHECK(rhythm.frequency == Catch::Approx(20.0));
  CHECK(rhythm.tempo == Catch::Approx(1200.0));
  // Steady taps land on the beat, so the figure stays at 1.
  CHECK(rhythm.figure == Catch::Approx(1.0));
  CHECK(rhythm.subdivision == 1);
  // Five beat-length intervals in 4/4: one full bar plus one beat.
  CHECK(rhythm.bar == 1);
  CHECK(rhythm.beat == 1);
}

TEST_CASE("Rhythm descriptor detects subdivisions against the beat",
          "[descriptors][rhythm]")
{
  Rhythm rhythm;

  // Establish a steady 80 ms beat.
  long t = tapRhythm(rhythm, 5, 80);
  double beatPeriod = rhythm.period;
  CHECK(beatPeriod == Catch::Approx(80.0));

  // One more beat, then a tap twice as fast: 40 ms reads as an eighth note.
  rhythm.update(1, t);
  rhythm.update(0, t + 2);
  rhythm.update(1, t + 40);

  CHECK(rhythm.figure == Catch::Approx(0.5));
  CHECK(rhythm.subdivision == 2);
  // A subdivided tap must not drag the beat estimate off its pulse.
  CHECK(rhythm.period == Catch::Approx(beatPeriod));
}

TEST_CASE("Rhythm descriptor restarts the pulse after a long silence",
          "[descriptors][rhythm]")
{
  Rhythm rhythm;
  long t = tapRhythm(rhythm, 3, 100);
  CHECK(rhythm.tempo == Catch::Approx(600.0));

  // A gap longer than `timeout` (3000 ms) ends the phrase.
  t += 5000;
  rhythm.update(1, t);
  rhythm.update(0, t + 2);
  CHECK(rhythm.tempo == 0.0);
  CHECK(rhythm.period == 0.0);

  // The next interval seeds a new pulse.
  rhythm.update(1, t + 250);
  CHECK(rhythm.period == Catch::Approx(250.0));
  CHECK(rhythm.tempo == Catch::Approx(240.0));
}

TEST_CASE("Rhythm descriptor tie() reads from external data",
          "[descriptors][rhythm]")
{
  int tap_data = 0;
  Rhythm rhythm;
  CHECK(rhythm.tie(&tap_data) == 1);

  // update() without a time uses the library's monotonic clock.
  tap_data = 1;
  CHECK(rhythm.update() == 1);
  CHECK(rhythm.onsetCount == 1);

  Rhythm untied;
  CHECK(untied.update() == 0);
}
