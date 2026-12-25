#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <chrono>
#include <thread>

using namespace puara_gestures;

TEST_CASE("Button descriptor tracks taps, press time, and hold", "[descriptors][button]")
{
  Button button;
  button.countInterval = 1;
  button.holdInterval = 1000;

  button.update(1);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  button.update(0);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  button.update(0);

  CHECK(button.tap == 1);
  CHECK(button.doubleTap == 0);
  CHECK(button.tripleTap == 0);
  CHECK(button.pressTime > 0);
  CHECK(button.count == 0);

  Button doubleTapButton;
  doubleTapButton.countInterval = 1;
  doubleTapButton.holdInterval = 1000;

  doubleTapButton.update(1);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  doubleTapButton.update(0);
  doubleTapButton.update(1);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  doubleTapButton.update(0);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  doubleTapButton.update(0);

  CHECK(doubleTapButton.tap == 0);
  CHECK(doubleTapButton.doubleTap == 1);
  CHECK(doubleTapButton.tripleTap == 0);

  Button holdButton;
  holdButton.countInterval = 1000;
  holdButton.holdInterval = 5;

  holdButton.update(1);
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  holdButton.update(1);

  CHECK(holdButton.hold == true);
}

TEST_CASE("Button compares fractional and negative inputs with a fractional threshold", "[descriptors][button]")
{
  Button button;
  button.threshold = 0.5;

  button.update(0.4);
  CHECK(button.press == false);
  button.update(0.7);
  CHECK(button.press == true);
  button.update(0.2);
  CHECK(button.press == false);

  Button signedInput;
  signedInput.update(-1.0);
  CHECK(signedInput.press == false);
  signedInput.update(1.0);
  CHECK(signedInput.press == true);
}

TEST_CASE("Button leaves the release of a hold out of the count", "[descriptors][button]")
{
  // A tap window longer than the hold, so the window is still open when the
  // hold ends.
  Button button;
  button.countInterval = 1000;
  button.holdInterval = 5;

  button.update(1);
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  button.update(1);
  REQUIRE(button.hold == true);

  button.update(0);
  CHECK(button.hold == false);
  CHECK(button.count == 0);

  // A quick tap right after the hold counts as one.
  button.update(1);
  button.update(0);
  CHECK(button.count == 1);
}

TEST_CASE("Button reports a tap on one update only", "[descriptors][button]")
{
  Button button;
  button.countInterval = 1;

  button.update(1);
  button.update(0);
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  button.update(0);
  REQUIRE(button.tap == 1);

  // The next press starts on the very next update.
  button.update(1);
  CHECK(button.tap == 0);
}

TEST_CASE("Button reports nothing for four releases or more", "[descriptors][button]")
{
  Button button;
  button.countInterval = 20;

  for(int i = 0; i < 4; ++i)
  {
    button.update(1);
    button.update(0);
  }
  REQUIRE(button.count == 4);
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  button.update(0);
  CHECK(button.count == 0);
  CHECK(button.tap == 0);
  CHECK(button.doubleTap == 0);
  CHECK(button.tripleTap == 0);
}
