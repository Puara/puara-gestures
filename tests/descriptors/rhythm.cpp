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

TEST_CASE("Rhythm descriptor guesses the meter from bar-length gaps",
          "[descriptors][rhythm]")
{
  Rhythm rhythm;
  rhythm.estimateTimeSignature = true;
  rhythm.timeSignatureNumerator = 4;
  rhythm.timeSignatureDenominator = 8;

  // Three taps on a 100 ms beat, then a gap of two beats, make a bar of three.
  long t = tapRhythm(rhythm, 3, 100);
  CHECK(rhythm.timeSignatureNumerator == 4);  // no gap seen yet
  rhythm.update(1, t + 100);
  rhythm.update(0, t + 102);
  CHECK(rhythm.figure == Catch::Approx(2.0));
  CHECK(rhythm.timeSignatureNumerator == 3);

  // Five taps in the next bar (the first was the tap above), then a gap.
  t = tapRhythm(rhythm, 4, 100, t + 200);
  rhythm.update(1, t + 100);
  rhythm.update(0, t + 102);
  CHECK(rhythm.timeSignatureNumerator == 5);
  // The guess never touches the denominator.
  CHECK(rhythm.timeSignatureDenominator == 8);

  // A second gap right after the first leaves a bar of one onset, which is
  // too short for a meter, so the numerator stays.
  t += 300;
  rhythm.update(1, t);
  rhythm.update(0, t + 2);
  CHECK(rhythm.figure == Catch::Approx(2.0));
  CHECK(rhythm.timeSignatureNumerator == 5);

  // With the estimate off, the same gaps leave the configured meter alone.
  Rhythm fixed;
  fixed.timeSignatureNumerator = 4;
  t = tapRhythm(fixed, 3, 100);
  fixed.update(1, t + 100);
  CHECK(fixed.timeSignatureNumerator == 4);
}

TEST_CASE("Rhythm descriptor snaps subdivisions and handles edge intervals",
          "[descriptors][rhythm]")
{
  Rhythm rhythm;
  long t = tapRhythm(rhythm, 4, 120);
  REQUIRE(rhythm.period == Catch::Approx(120.0));

  // A triplet splits the beat in three.
  rhythm.update(1, t);
  rhythm.update(0, t + 2);
  rhythm.update(1, t + 40);
  rhythm.update(0, t + 42);
  CHECK(rhythm.figure == Catch::Approx(1.0 / 3.0));
  CHECK(rhythm.subdivision == 3);

  // A sixteenth splits it in four.
  rhythm.update(1, t + 70);
  rhythm.update(0, t + 72);
  CHECK(rhythm.figure == Catch::Approx(0.25));
  CHECK(rhythm.subdivision == 4);

  // An interval longer than two beats does not subdivide the beat.
  rhythm.update(1, t + 370);
  rhythm.update(0, t + 370);
  CHECK(rhythm.figure == Catch::Approx(2.5));
  CHECK(rhythm.subdivision == 1);
  CHECK(rhythm.period == Catch::Approx(120.0));

  // Two onsets with the same time count, but measure nothing.
  unsigned int count = rhythm.onsetCount;
  rhythm.update(1, t + 370);
  CHECK(rhythm.onset == true);
  CHECK(rhythm.onsetCount == count + 1);
  CHECK(rhythm.interval == Catch::Approx(0.0).margin(1e-12));
  CHECK(rhythm.figure == Catch::Approx(2.5));
  CHECK(rhythm.tempo == Catch::Approx(500.0));
}

TEST_CASE("Rhythm descriptor restarts the beat count after a long silence",
          "[descriptors][rhythm]")
{
  Rhythm rhythm;
  rhythm.timeSignatureNumerator = 4;

  // A beat and a subdivision leave the beat phase in the middle of a beat.
  long t = tapRhythm(rhythm, 3, 100);
  rhythm.update(1, t - 60);
  rhythm.update(0, t - 58);

  // After the silence the new phrase counts beats like a new detector.
  Rhythm fresh;
  fresh.timeSignatureNumerator = 4;
  const long times[] = {5000, 5100, 5160, 5200};
  for(long time : times)
  {
    rhythm.update(1, time);
    rhythm.update(0, time + 2);
    fresh.update(1, time);
    fresh.update(0, time + 2);
    CHECK(rhythm.period == Catch::Approx(fresh.period));
    CHECK(rhythm.beat == fresh.beat);
  }
  CHECK(rhythm.beat == 2);
}

TEST_CASE("Rhythm descriptor tied constructor and current_value()",
          "[descriptors][rhythm]")
{
  int tap_data = 1;
  Rhythm rhythm(&tap_data);
  CHECK(rhythm.update() == 1);
  CHECK(rhythm.onset == true);
  CHECK(rhythm.onsetCount == 1);

  // A held input gives no new onset.
  CHECK(rhythm.update() == 1);
  CHECK(rhythm.onset == false);
  CHECK(rhythm.onsetCount == 1);

  Rhythm timed;
  tapRhythm(timed, 3, 250);
  CHECK(timed.current_value() == Catch::Approx(240.0));
  CHECK(timed.current_value() == Catch::Approx(timed.tempo));
}

TEST_CASE("Rhythm descriptor reset() behaves like a fresh detector",
          "[descriptors][rhythm]")
{
  Rhythm used;
  used.timeSignatureNumerator = 3;
  used.smoothing = 0.8;

  // Steady beats, then a subdivision that leaves the beat phase mid-beat,
  // and the input held down.
  long t = tapRhythm(used, 4, 100);
  used.update(1, t - 60);
  REQUIRE(used.onsetCount == 5);

  used.reset();
  CHECK(used.onset == false);
  CHECK(used.onsetCount == 0);
  CHECK(used.interval == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.frequency == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.period == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.tempo == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.figure == Catch::Approx(0.0).margin(1e-12));
  CHECK(used.subdivision == 1);
  CHECK(used.beat == 0);
  CHECK(used.bar == 0);
  CHECK(used.timeSignatureNumerator == 3);  // configuration kept
  CHECK(used.smoothing == Catch::Approx(0.8));

  // Without the reset the held input would hide the first tap, and the old
  // onset time would give it an interval.
  Rhythm fresh;
  fresh.timeSignatureNumerator = 3;
  fresh.smoothing = 0.8;
  const long times[] = {1000, 1100, 1200, 1260, 1300, 1400};
  for(long time : times)
  {
    used.update(1, time);
    fresh.update(1, time);
    CHECK(used.onset == fresh.onset);
    CHECK(used.interval == Catch::Approx(fresh.interval));
    CHECK(used.period == Catch::Approx(fresh.period));
    CHECK(used.beat == fresh.beat);
    CHECK(used.bar == fresh.bar);
    used.update(0, time + 2);
    fresh.update(0, time + 2);
  }
  CHECK(used.onsetCount == 6);
  CHECK(used.bar == 1);
  CHECK(used.beat == 1);
}

TEST_CASE("Rhythm descriptor follows a new tempo after three similar intervals",
          "[descriptors][rhythm]")
{
  for(long newInterval : {630L, 700L, 850L, 300L, 360L})
  {
    CAPTURE(newInterval);
    Rhythm rhythm;
    // The taps end at `t`, one beat of 500 ms before the first new interval.
    long t = tapRhythm(rhythm, 6, 500);
    rhythm.update(1, t);
    rhythm.update(0, t + 2);
    REQUIRE(rhythm.tempo == Catch::Approx(120.0));

    // Two new intervals could still be an ornament.
    tapRhythm(rhythm, 2, newInterval, t + newInterval);
    CHECK(rhythm.tempo == Catch::Approx(120.0));

    tapRhythm(rhythm, 1, newInterval, t + 3 * newInterval);
    CHECK(rhythm.period == Catch::Approx(static_cast<double>(newInterval)));
    CHECK(rhythm.figure == Catch::Approx(1.0));
  }
}

TEST_CASE("Rhythm descriptor keeps the tempo through subdivisions and mixed figures",
          "[descriptors][rhythm]")
{
  // Runs of eighths, triplets, sixteenths and half notes.
  for(long interval : {250L, 167L, 125L, 1000L})
  {
    CAPTURE(interval);
    Rhythm rhythm;
    long t = tapRhythm(rhythm, 6, 500);
    tapRhythm(rhythm, 9, interval, t);
    CHECK(rhythm.tempo == Catch::Approx(120.0));
  }

  // A swing pattern (long, short) never repeats an interval.
  Rhythm swing;
  long t = tapRhythm(swing, 6, 500);
  for(int i = 0; i < 8; ++i)
  {
    swing.update(1, t);
    swing.update(0, t + 2);
    t += i % 2 == 0 ? 335 : 165;
  }
  CHECK(swing.tempo == Catch::Approx(120.0));
}
