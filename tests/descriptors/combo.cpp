#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <puara/gestures.h>

#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace puara_gestures;

namespace
{
// Pushes inputs and calls update() after each one, as a loop would.
struct Player
{
  Combo combo;
  int A = combo.symbol("A");
  int B = combo.symbol("B");
  int jab = combo.symbol("jabX+", Combo::Event);
  int doubleTap = combo.symbol("doubletap", Combo::Event);
  std::vector<std::string> fired;

  void update(long t)
  {
    combo.update(t);
    if(combo.trigger)
      fired.push_back(combo.name());
  }

  void direction(int value, long t)
  {
    combo.direction(value, t);
    update(t);
  }

  void press(int id, long t)
  {
    combo.press(id, t);
    update(t);
  }

  void release(int id, long t)
  {
    combo.release(id, t);
    update(t);
  }

  void event(int id, long t)
  {
    combo.event(id, t);
    update(t);
  }

  // One direction every `step` ms, then a short press of A.
  void motion(const std::string& directions, long t, long step = 50)
  {
    for(char c : directions)
    {
      direction(c - '0', t);
      t += step;
    }
    press(A, t);
    release(A, t + 10);
  }

  // Updates without input, every 10 ms.
  void wait(long from, long to)
  {
    for(long t = from; t <= to; t += 10)
      update(t);
  }
};

using Names = std::vector<std::string>;
}

TEST_CASE("Combo fires a motion once, faster motions with a higher speed", "[combo]")
{
  Player slow;
  slow.combo.add("hadouken", "236A");
  slow.motion("236", 1000, 100);
  slow.wait(1310, 3000);
  REQUIRE(slow.fired == Names{"hadouken"});
  CHECK(slow.combo.index == 0);
  CHECK(slow.combo.count == 1);
  CHECK(slow.combo.durationMs == 300);
  CHECK(slow.combo.speed == Catch::Approx(0.5));

  Player fast;
  fast.combo.add("hadouken", "236A");
  fast.motion("236", 1000, 20);
  REQUIRE(fast.fired == Names{"hadouken"});
  CHECK(fast.combo.durationMs == 60);
  CHECK(fast.combo.speed == Catch::Approx(0.9));
  CHECK(fast.combo.speed > slow.combo.speed);
}

TEST_CASE("Combo trigger lasts one update and the other outputs stay", "[combo]")
{
  Player p;
  p.combo.add("hadouken", "236A");
  CHECK(p.combo.index == -1);
  CHECK(std::string(p.combo.name()).empty());

  for(auto [d, t] : {std::pair{2, 1000L}, {3, 1050L}, {6, 1100L}})
    p.combo.direction(d, t);
  p.combo.press(p.A, 1150);
  CHECK(p.combo.update(1150));
  CHECK(p.combo.trigger);
  CHECK_FALSE(p.combo.update(1151));
  CHECK_FALSE(p.combo.trigger);
  CHECK(p.combo.index == 0);
  CHECK(std::string(p.combo.name()) == "hadouken");
  CHECK(p.combo.durationMs == 150);
}

TEST_CASE("Combo gap and window limits", "[combo]")
{
  Player p;
  p.combo.add("hadouken", "236A");

  SECTION("a gap of exactly gapMs is accepted")
  {
    p.direction(2, 0);
    p.direction(3, 200);
    p.direction(6, 300);
    p.press(p.A, 400);
    CHECK(p.fired.size() == 1);
  }
  SECTION("a longer gap is refused")
  {
    p.direction(2, 0);
    p.direction(3, 201);
    p.direction(6, 300);
    p.press(p.A, 400);
    p.wait(410, 2000);
    CHECK(p.fired.empty());
  }
  SECTION("a total of exactly windowMs is accepted, with a speed of 0")
  {
    p.motion("236", 0, 200);
    CHECK(p.fired.size() == 1);
    CHECK(p.combo.speed == Catch::Approx(0.0));
  }
  SECTION("a longer total is refused")
  {
    p.combo.windowMs = 599;
    p.motion("236", 0, 200);
    p.wait(620, 2000);
    CHECK(p.fired.empty());
  }
  SECTION("an earlier input that fits the gaps is found behind a newer one")
  {
    // The 3 at 300 is too far from the 2, and the 3 at 150 fits.
    p.combo.remove("hadouken");
    p.combo.add("short", "23A");
    p.direction(2, 0);
    p.direction(3, 150);
    p.direction(6, 200);
    p.direction(3, 300);
    p.press(p.A, 350);
    CHECK(p.fired == Names{"short"});
  }
}

TEST_CASE("Combo lenient diagonals", "[combo]")
{
  Player p;
  p.combo.add("hadouken", "236A");

  SECTION("a skipped diagonal is accepted when on")
  {
    p.motion("26", 0);
    CHECK(p.fired.size() == 1);
    CHECK(p.combo.durationMs == 100);
  }
  SECTION("a skipped diagonal is refused when off")
  {
    p.combo.lenientDiagonals = false;
    p.motion("26", 0);
    CHECK(p.fired.empty());
  }
  SECTION("the first and the last steps are required")
  {
    p.combo.add("low", "3A");
    p.combo.add("roll", "23");
    p.press(p.A, 0);
    p.release(p.A, 10);
    p.direction(2, 1000);
    p.wait(1010, 1500);
    CHECK(p.fired.empty());
    p.motion("3", 3000);
    CHECK(p.fired == Names{"low"});
  }
  SECTION("two diagonals in a row can be skipped")
  {
    p.combo.add("wide", "2136B");
    p.direction(2, 0);
    p.direction(6, 50);
    p.press(p.B, 100);
    CHECK(p.fired == Names{"wide"});
  }
}

TEST_CASE("Combo noise between the steps", "[combo]")
{
  Player p;
  p.combo.add("hadouken", "236A");
  p.combo.add("dash", "66");

  SECTION("a stray direction is accepted when on")
  {
    p.motion("2136", 0);
    CHECK(p.fired == Names{"hadouken"});
  }
  SECTION("a stray direction is refused when off")
  {
    p.combo.allowNoise = false;
    p.motion("2136", 0);
    CHECK(p.fired.empty());
    p.motion("236", 2000);
    CHECK(p.fired == Names{"hadouken"});
  }
  SECTION("neutral is never noise")
  {
    for(bool noise : {true, false})
    {
      Player q;
      q.combo.allowNoise = noise;
      q.combo.add("dash", "66");
      q.direction(6, 0);
      q.direction(5, 50);
      q.direction(6, 100);
      CHECK(q.fired == Names{"dash"});
    }
  }
  SECTION("neutral is required where the command writes it")
  {
    p.combo.remove("dash");
    p.combo.add("strict", "656");
    p.direction(6, 0);
    p.direction(3, 50);
    p.direction(6, 100);
    CHECK(p.fired.empty());
    p.direction(5, 150);
    p.direction(6, 200);
    CHECK(p.fired == Names{"strict"});
  }
}

TEST_CASE("Combo priority follows the registration order", "[combo]")
{
  Player first;
  first.combo.add("shoryuken", "623A");
  first.combo.add("hadouken", "236A");
  first.motion("6236", 0);
  first.wait(300, 1000);
  CHECK(first.fired == Names{"shoryuken"});

  Player second;
  second.combo.add("hadouken", "236A");
  second.combo.add("shoryuken", "623A");
  second.motion("6236", 0);
  second.wait(300, 1000);
  CHECK(second.fired == Names{"hadouken"});
}

TEST_CASE("Combo uses each input once", "[combo]")
{
  Player p;
  p.combo.add("hadouken", "236A");

  SECTION("a second press of A does not repeat the command")
  {
    p.motion("236", 0);
    p.press(p.A, 200);
    p.wait(210, 1000);
    CHECK(p.fired.size() == 1);
  }
  SECTION("a repeated press() or direction() is one input")
  {
    p.combo.add("twice", "A > A");
    for(long t = 0; t < 100; t += 10)
    {
      p.combo.direction(2, t);
      p.press(p.A, t);
    }
    CHECK(p.fired.empty());
    p.release(p.A, 110);
    p.press(p.A, 120);
    CHECK(p.fired == Names{"twice"});
  }
  SECTION("minInterval ignores a command that comes too soon")
  {
    p.combo.minInterval = 1000;
    p.motion("236", 0); // fires at 150
    p.motion("236", 500);
    p.motion("236", 990); // completes at 1140
    p.wait(1160, 1400);
    CHECK(p.fired.size() == 1);
    p.motion("236", 1500);
    CHECK(p.fired.size() == 2);
  }
  SECTION("the inputs of an ignored command do not fire later")
  {
    p.combo.minInterval = 100;
    p.motion("236", 0, 20);   // fires at 60
    p.motion("236", 80, 20);  // ignored at 140
    p.press(p.A, 170);
    p.wait(180, 1000);
    CHECK(p.fired.size() == 1);
  }
}

TEST_CASE("Combo reports two commands completed in one loop", "[combo]")
{
  Combo combo;
  const int A = combo.symbol("A");
  const int B = combo.symbol("B");
  combo.add("a", "A");
  combo.add("b", "B");
  combo.press(B, 10);
  combo.press(A, 10);
  REQUIRE(combo.update(10));
  CHECK(std::string(combo.name()) == "a");
  REQUIRE(combo.update(20));
  CHECK(std::string(combo.name()) == "b");
  CHECK_FALSE(combo.update(30));

  // A command on both, registered first, wins when they arrive together.
  Combo chord;
  const int C = chord.symbol("C");
  const int D = chord.symbol("D");
  chord.add("both", "C&D");
  chord.add("c", "C");
  chord.press(C, 10);
  chord.press(D, 10);
  REQUIRE(chord.update(10));
  CHECK(std::string(chord.name()) == "both");
  CHECK_FALSE(chord.update(20));
}

TEST_CASE("Combo charge", "[combo]")
{
  Player p;
  p.combo.add("sonicboom", "[4]6A");

  const auto charge = [](Player& q, long duration) {
    q.direction(4, 0);
    q.wait(10, duration - 10);
    q.direction(6, duration);
    q.press(q.A, duration + 60);
  };

  SECTION("chargeMs is enough")
  {
    charge(p, 800);
    CHECK(p.fired.size() == 1);
  }
  SECTION("less is refused")
  {
    charge(p, 790);
    CHECK(p.fired.empty());
  }
  SECTION("the length of the hold does not change the speed")
  {
    charge(p, 5000);
    CHECK(p.combo.durationMs == 60);
    CHECK(p.combo.speed == Catch::Approx(0.9));
    Player q;
    q.combo.add("sonicboom", "[4]6A");
    charge(q, 800);
    CHECK(q.combo.speed == p.combo.speed);
  }
  SECTION("the pause after the hold counts from its end")
  {
    p.direction(4, 0);
    p.direction(5, 1000);
    p.direction(6, 1200);
    p.press(p.A, 1250);
    CHECK(p.fired.size() == 1);
    CHECK(p.combo.durationMs == 250);
  }
  SECTION("a pause after the hold longer than gapMs is refused")
  {
    p.direction(4, 0);
    p.direction(5, 1000);
    p.direction(6, 1201);
    p.press(p.A, 1250);
    CHECK(p.fired.empty());
  }
  SECTION("a charge that moves between 1 and 4 needs lenientDiagonals")
  {
    for(bool lenient : {true, false})
    {
      Player q;
      q.combo.lenientDiagonals = lenient;
      q.combo.add("sonicboom", "[4]6A");
      q.direction(1, 0);
      q.direction(4, 400);
      q.direction(1, 600);
      q.direction(6, 800);
      q.press(q.A, 850);
      CHECK(q.fired.size() == (lenient ? 1 : 0));
    }
  }
  SECTION("leaving the direction restarts the charge")
  {
    p.direction(4, 0);
    p.direction(5, 400);
    p.direction(4, 420);
    p.direction(6, 1000);
    p.press(p.A, 1050);
    CHECK(p.fired.empty());
  }
  SECTION("buttons played during the charge")
  {
    p.direction(1, 0);
    p.press(p.B, 100);
    p.release(p.B, 150);
    p.direction(4, 500);
    p.direction(6, 900);
    p.press(p.A, 950);
    CHECK(p.fired.size() == 1);
  }
  SECTION("a diagonal of the command can also belong to a new charge")
  {
    // The second 1 is the step after the charge, and it could start another
    // charge of [2].
    Player q;
    q.combo.add("low", "[2]1A");
    q.direction(1, 0);
    q.direction(4, 850);
    q.direction(1, 870);
    q.press(q.A, 950);
    CHECK(q.fired.size() == 1);
  }
  SECTION("a diagonal can stay down after its step")
  {
    // The 3 is the step after the charge. It then lasts long enough to be
    // another charge of [2], which started too late for [A].
    Player q;
    q.combo.add("low", "[2]3[A]1");
    q.direction(1, 0);
    q.direction(6, 900);
    q.direction(3, 1050);
    q.press(q.A, 1200);
    q.direction(1, 2100);
    CHECK(q.fired.size() == 1);
  }
  SECTION("a short return to the direction does not hide a complete charge")
  {
    p.direction(4, 0);
    p.direction(6, 900);
    p.direction(4, 930);
    p.direction(6, 960);
    p.press(p.A, 1000);
    CHECK(p.fired.size() == 1);
  }
}

TEST_CASE("Combo hold on a button", "[combo]")
{
  Player p;

  SECTION("a last hold fires once, while it is held")
  {
    p.combo.add("super", "236[A]");
    p.direction(2, 0);
    p.direction(3, 50);
    p.direction(6, 100);
    p.press(p.A, 150);
    p.wait(160, 940);
    CHECK(p.fired.empty());
    CHECK(p.combo.progress == Catch::Approx(0.75));
    p.update(950);
    CHECK(p.fired == Names{"super"});
    CHECK(p.combo.durationMs == 150);
    p.wait(960, 4000);
    p.release(p.A, 4010);
    CHECK(p.fired.size() == 1);
  }
  SECTION("a last hold released early does not fire")
  {
    p.combo.add("super", "[A]");
    p.press(p.A, 0);
    p.release(p.A, 700);
    p.wait(710, 2000);
    CHECK(p.fired.empty());
  }
  SECTION("a hold that ended between two updates fires")
  {
    p.combo.add("super", "[A]");
    p.combo.press(p.A, 0);
    p.combo.release(p.A, 850);
    p.update(900);
    CHECK(p.fired.size() == 1);
  }
  SECTION("the next step can come while the button is still held")
  {
    p.combo.add("pair", "[A]B");
    p.press(p.A, 0);
    p.press(p.B, 700);
    p.release(p.B, 720);
    CHECK(p.fired.empty());
    p.press(p.B, 900);
    CHECK(p.fired.size() == 1);
    CHECK(p.combo.durationMs == 0);
  }
}

TEST_CASE("Combo simultaneous symbols", "[combo]")
{
  for(bool reversed : {false, true})
  {
    Player p;
    p.combo.add("together", "A&B");
    p.press(reversed ? p.B : p.A, 0);
    CHECK(p.fired.empty());
    p.press(reversed ? p.A : p.B, 50);
    CHECK(p.fired.size() == 1);
    CHECK(p.combo.speed == Catch::Approx(1.0));

    Player late;
    late.combo.add("together", "A&B");
    late.press(reversed ? late.B : late.A, 0);
    late.press(reversed ? late.A : late.B, 51);
    CHECK(late.fired.empty());
  }

  for(const char* text : {"6+A", "6&A", "6 & A"})
  {
    Player p;
    REQUIRE(p.combo.add("forward", text) == 0);
    p.press(p.A, 0);
    p.direction(6, 30);
    CHECK(p.fired.size() == 1);
  }

  Player motion;
  motion.combo.add("super", "23 6+A > B");
  motion.direction(2, 0);
  motion.direction(3, 50);
  motion.press(motion.A, 90);
  motion.direction(6, 100);
  motion.press(motion.B, 200);
  CHECK(motion.fired.size() == 1);
}

TEST_CASE("Combo simultaneous symbols with a held direction", "[combo]")
{
  Player p;

  SECTION("each press fires while the direction is held")
  {
    p.combo.add("forward", "6+A");
    p.direction(6, 0);
    for(long t : {1000L, 1300L, 9000L})
    {
      p.press(p.A, t);
      CHECK(p.combo.speed == Catch::Approx(1.0));
      p.release(p.A, t + 50);
    }
    CHECK(p.fired.size() == 3);
    p.wait(9060, 9500);
    p.direction(5, 9510);
    p.press(p.A, 9600);
    CHECK(p.fired.size() == 3);
  }
  SECTION("only the direction can be older than simultaneousMs")
  {
    p.combo.add("forward", "6+A");
    p.combo.add("together", "A&B");
    p.press(p.A, 0);
    p.direction(6, 51);
    p.press(p.B, 100);
    CHECK(p.fired.empty());
  }
  SECTION("another direction does not count")
  {
    p.combo.add("forward", "6+A");
    p.direction(3, 0);
    p.press(p.A, 500);
    CHECK(p.fired.empty());
  }
  SECTION("the direction of the previous command can be held")
  {
    p.combo.add("hadouken", "236A");
    p.combo.add("forward", "6+A");
    p.motion("236", 0);
    p.press(p.A, 1000);
    CHECK(p.fired == Names{"hadouken", "forward"});
  }
  SECTION("a charge goes on")
  {
    p.combo.add("sonicboom", "[4]6A");
    p.combo.add("back", "4+B");
    p.direction(4, 0);
    p.press(p.B, 600);
    p.direction(6, 900);
    p.press(p.A, 950);
    CHECK(p.fired == Names{"back", "sonicboom"});
  }
  SECTION("a direction played together with the button is used")
  {
    p.combo.add("forward", "6+A");
    p.combo.add("dash", "66");
    p.direction(6, 0);
    p.press(p.A, 40);
    p.direction(5, 80);
    p.direction(6, 120);
    CHECK(p.fired == Names{"forward"});
  }
  SECTION("a single direction step needs its own input")
  {
    for(bool noise : {true, false})
    {
      Player q;
      q.combo.allowNoise = noise;
      q.combo.add("dash", "66+A");
      q.direction(6, 0);
      q.press(q.A, 100);
      q.release(q.A, 110);
      CHECK(q.fired.empty());
      q.direction(5, 1000);
      q.direction(6, 1100);
      q.direction(5, 1150);
      q.direction(6, 1200);
      q.press(q.A, 1300);
      CHECK(q.fired == Names{"dash"});
      CHECK(q.combo.durationMs == 200);
    }
  }
  SECTION("two steps can share the held direction")
  {
    for(bool noise : {true, false})
    {
      Player q;
      q.combo.allowNoise = noise;
      q.combo.add("chain", "6+A > 6+B");
      q.direction(6, 0);
      q.press(q.A, 1000);
      q.press(q.B, 1150);
      CHECK(q.fired == Names{"chain"});
    }
  }
  SECTION("inputs between the steps are still noise")
  {
    p.combo.allowNoise = false;
    p.combo.add("low", "2 6+A");
    p.direction(2, 0);
    p.direction(6, 50);
    CHECK(p.combo.progress == Catch::Approx(0.5));
    p.press(p.B, 100);
    CHECK(p.combo.progress == 0.0);
    p.press(p.A, 150);
    CHECK(p.fired.empty());
    p.release(p.A, 160);
    p.direction(2, 1000);
    p.direction(6, 1050);
    p.press(p.A, 1150);
    CHECK(p.fired == Names{"low"});
  }
}

TEST_CASE("Combo with symbols from other descriptors", "[combo]")
{
  Player p;
  p.combo.add("jabdouble", "jabX+ > doubletap");
  p.event(p.doubleTap, 0);
  p.event(p.jab, 100);
  p.wait(110, 1000);
  CHECK(p.fired.empty());
  p.event(p.jab, 2000);
  p.event(p.doubleTap, 2150);
  CHECK(p.fired == Names{"jabdouble"});
}

TEST_CASE("Combo progress", "[combo]")
{
  Player p;
  p.combo.add("other", "88B");
  p.combo.add("hadouken", "236A");
  p.update(0);
  CHECK(p.combo.progress == 0.0);
  CHECK(p.combo.progressIndex == -1);
  p.direction(2, 10);
  CHECK(p.combo.progress == Catch::Approx(0.25));
  CHECK(p.combo.progressIndex == 1);
  p.direction(3, 60);
  CHECK(p.combo.progress == Catch::Approx(0.5));
  p.direction(6, 110);
  CHECK(p.combo.progress == Catch::Approx(0.75));

  SECTION("back to 0 when the time is over")
  {
    p.update(310);
    CHECK(p.combo.progress == Catch::Approx(0.75));
    p.update(311);
    CHECK(p.combo.progress == 0.0);
    CHECK(p.combo.progressIndex == -1);
  }
  SECTION("1 on the trigger, then 0")
  {
    p.press(p.A, 160);
    CHECK(p.combo.progress == 1.0);
    CHECK(p.combo.progressIndex == 1);
    p.update(170);
    CHECK(p.combo.progress == 0.0);
  }
  SECTION("a charge counts once it is long enough")
  {
    Player q;
    q.combo.add("sonicboom", "[4]6A");
    q.direction(4, 0);
    q.update(790);
    CHECK(q.combo.progress == 0.0);
    q.update(800);
    CHECK(q.combo.progress == Catch::Approx(1.0 / 3.0));
    q.update(9000);
    CHECK(q.combo.progress == Catch::Approx(1.0 / 3.0));
    q.direction(5, 9010);
    q.update(9210);
    CHECK(q.combo.progress == Catch::Approx(1.0 / 3.0));
    q.update(9211);
    CHECK(q.combo.progress == 0.0);
  }
}

TEST_CASE("Combo symbols", "[combo]")
{
  Combo combo;
  const int A = combo.symbol("A");
  CHECK(A >= 10);
  CHECK(combo.symbol("A") == A);
  CHECK(combo.symbol("AB") != A);
  CHECK(combo.symbol("jabX-", Combo::Event) > A);
  CHECK(combo.symbol("_x.1") > A);
  for(const char* wrong : {"", "6", "6A", "+A", "A B", "A&B", "A>B", "[A]"})
    CHECK(combo.symbol(wrong) == -1);
  CHECK(combo.symbol(nullptr) == -1);

  // Unknown ids and directions are ignored.
  combo.add("a", "A");
  combo.press(-1, 0);
  combo.press(6, 0);
  combo.event(1000, 0);
  combo.release(1000, 0);
  combo.direction(0, 0);
  combo.direction(10, 0);
  CHECK_FALSE(combo.update(0));
}

TEST_CASE("Combo parse errors leave the other commands working", "[combo]")
{
  Player p;
  REQUIRE(p.combo.add("hadouken", "236A") == 0);

  CHECK(p.combo.add("x", "") == Combo::EmptySequence);
  CHECK(p.combo.add("x", "  ") == Combo::EmptySequence);
  CHECK(p.combo.add("x", nullptr) == Combo::EmptySequence);
  CHECK(p.combo.add("x", "236C") == Combo::UnknownSymbol);
  CHECK(p.combo.add("x", "AB") == Combo::UnknownSymbol);
  CHECK(p.combo.add("x", "A+B") == Combo::UnknownSymbol);
  CHECK(p.combo.add("x", "[doubletap]") == Combo::HoldOnEvent);
  CHECK(p.combo.add("hadouken", "A") == Combo::DuplicateName);
  CHECK(p.combo.add("x", "1&2&3&4&A") == Combo::TooLong);
  CHECK(p.combo.add("x", std::string(65, '6').c_str())
        == Combo::TooLong);
  for(const char* wrong :
      {"206", ">A", "A>", "A>>B", "A&", "&A", "6+", "6 +A", "[4", "[]", "[46]", "[A&B]",
       "[4]&A", "[4]+A", "A&[4]", "A&A", "A,B", "]"})
  {
    INFO(wrong);
    CHECK(p.combo.add("x", wrong) == Combo::SyntaxError);
  }

  for(const char* right : {"A B", " A>B ", "A > B", "[ 4 ] 6A", "[2]8B", "A[4]", "1&2&3&4"})
  {
    INFO(right);
    CHECK(p.combo.add("x", right) == 1);
    CHECK(p.combo.remove("x"));
  }

  p.motion("236", 0);
  CHECK(p.fired == Names{"hadouken"});

  Combo small(64, 1);
  small.symbol("A");
  CHECK(small.add("a", "A") == 0);
  CHECK(small.add("b", "A") == Combo::TooManyCommands);
}

TEST_CASE("Combo remove", "[combo]")
{
  Player p;
  p.combo.add("shoryuken", "623A");
  p.combo.add("hadouken", "236A");
  p.combo.add("b", "B");
  p.combo.add("dash", "66");

  p.press(p.B, 0);
  p.release(p.B, 10);
  CHECK(p.combo.index == 2);
  CHECK(p.combo.remove("hadouken"));
  CHECK_FALSE(p.combo.remove("hadouken"));
  CHECK_FALSE(p.combo.remove(nullptr));
  CHECK(p.combo.index == 1);
  CHECK(std::string(p.combo.name()) == "b");

  p.motion("236", 1000);
  p.direction(5, 2000);
  p.motion("623", 3000);
  p.press(p.B, 5000);
  CHECK(p.fired == Names{"b", "shoryuken", "b"});

  CHECK(p.combo.remove("b"));
  CHECK(p.combo.index == -1);
  CHECK(std::string(p.combo.name()).empty());
  CHECK(p.combo.add("hadouken", "236A") == 2);
}

TEST_CASE("Combo reset and time going back", "[combo]")
{
  Player p;
  p.combo.add("hadouken", "236A");
  p.combo.add("sonicboom", "[4]6A");

  SECTION("reset clears the inputs and keeps the commands")
  {
    p.motion("236", 0);
    p.direction(2, 1000);
    p.direction(3, 1050);
    p.combo.reset();
    CHECK(p.combo.count == 0);
    CHECK(p.combo.index == -1);
    CHECK(p.combo.progress == 0.0);
    p.direction(6, 1100);
    p.press(p.A, 1150);
    CHECK(p.fired.size() == 1);
    p.release(p.A, 1160);
    p.motion("236", 0); // the time can start again
    CHECK(p.fired.size() == 2);
  }
  SECTION("inputs from before a jump back do not take part")
  {
    p.direction(2, 5000);
    p.direction(3, 5050);
    p.direction(6, 0);
    p.press(p.A, 50);
    CHECK(p.fired.empty());
    p.release(p.A, 60);
    p.motion("236", 1000);
    CHECK(p.fired == Names{"hadouken"});
  }
  SECTION("a state held during a jump back charges from the new time")
  {
    p.direction(4, 5000);
    p.update(0);
    p.direction(6, 700);
    p.press(p.A, 750);
    CHECK(p.fired.empty());
    p.release(p.A, 760);
    p.direction(4, 1000);
    p.update(100);
    p.direction(6, 900);
    p.press(p.A, 950);
    CHECK(p.fired == Names{"sonicboom"});
  }
  SECTION("a button held during a jump back does not count as pressed again")
  {
    p.combo.add("a", "A");
    p.press(p.A, 5000);
    REQUIRE(p.fired == Names{"a"});
    p.press(p.A, 0);
    p.press(p.A, 10);
    CHECK(p.fired.size() == 1);
  }
}

TEST_CASE("Combo keeps the states still held when the history is full", "[combo]")
{
  Player p;
  p.combo.add("sonicboom", "[4]6B");
  p.combo.add("back", "4+A");
  p.direction(4, 0);
  long t = 100;
  for(int i = 0; i < 200; i++, t += 100)
  {
    p.press(p.A, t);
    p.release(p.A, t + 50);
  }
  CHECK(p.combo.count == 200);
  p.direction(6, t);
  p.press(p.B, t + 50);
  CHECK(p.combo.count == 201);
  CHECK(p.fired.back() == "sonicboom");
}

TEST_CASE("Combo with a full history", "[combo]")
{
  Combo combo(4, 2);
  const int A = combo.symbol("A");
  REQUIRE(combo.add("hadouken", "236A") == 0);
  CHECK(combo.add("long", "23626") == Combo::TooLong);
  int fired = 0;
  long t = 0;
  for(int i = 0; i < 50; i++)
  {
    for(int d : {1, 2, 3, 6})
      combo.direction(d, t += 20);
    combo.press(A, t += 20);
    fired += combo.update(t);
    combo.release(A, t += 20);
    combo.update(t);
  }
  CHECK(fired == 50);

  // Copies are independent.
  Combo copy = combo;
  copy.remove("hadouken");
  for(int d : {1, 2, 3, 6})
    combo.direction(d, t += 20);
  combo.press(A, t += 20);
  CHECK(combo.update(t));
}

TEST_CASE("Combo group registration", "[combo]")
{
  Combo combo;
  const int plain = combo.symbol("zone7");
  const int zone = combo.group("zone", 3);
  REQUIRE(zone > plain);
  CHECK(combo.symbol("zone0") == zone);
  CHECK(combo.symbol("zone2") == zone + 2);
  CHECK(combo.add("slide", "zone0 > zone1&zone2 > [zone2]") == 0);
  CHECK(combo.add("missing", "zone3") == Combo::UnknownSymbol);

  CHECK(combo.group("zone", 2) == -1);
  CHECK(combo.group("other", 0) == -1);
  CHECK(combo.group("2d", 2) == -1);
  CHECK(combo.group("a b", 2) == -1);
  CHECK(combo.group("", 2) == -1);
  CHECK(combo.group(nullptr, 2) == -1);

  // Nothing stays from a group that was refused.
  CHECK(combo.group("zon", 1) >= 0);
  Combo other;
  other.symbol("hand1");
  CHECK(other.group("hand", 2) == -1);
  CHECK(other.add("hand", "hand0") == Combo::UnknownSymbol);
}

TEST_CASE("Combo group has one state at a time", "[combo]")
{
  Player p;
  const int zone = p.combo.group("zone", 4);
  const auto set = [&](int state, long t) {
    p.combo.set(zone, state, t);
    p.update(t);
  };

  SECTION("a slide over the zones")
  {
    p.combo.add("slide", "zone0 > zone1 > zone3");
    for(auto [state, t] : {std::pair{0, 0L}, {0, 10L}, {1, 100L}, {1, 150L}, {3, 200L}, {3, 250L}})
      set(state, t);
    CHECK(p.fired == Names{"slide"});
    CHECK(p.combo.durationMs == 200);
  }
  SECTION("a new state ends the hold of the previous one")
  {
    p.combo.add("hold", "[zone1] > A");
    set(1, 0);
    set(2, 700);
    p.press(p.A, 900);
    CHECK(p.fired.empty());
    p.release(p.A, 910);
    set(1, 1000);
    set(-1, 1900);
    p.press(p.A, 1950);
    CHECK(p.fired == Names{"hold"});
  }
  SECTION("press() also replaces the previous state")
  {
    p.combo.add("hold", "[zone1]");
    set(1, 0);
    p.press(zone + 2, 500);
    p.wait(510, 2000);
    CHECK(p.fired.empty());
    set(1, 2000);
    p.wait(2010, 2800);
    CHECK(p.fired == Names{"hold"});
  }
  SECTION("values that are not a state are ignored")
  {
    const int after = p.combo.symbol("after");
    REQUIRE(after == zone + 4);
    p.combo.add("after", "after");
    p.combo.add("A", "A");
    p.combo.add("hold", "[zone1]");
    set(1, 0);
    set(4, 100);
    p.combo.set(0, p.A, 100);
    set(-2, 200);
    p.combo.set(p.A, 0, 300);
    p.combo.set(zone + 1, 0, 300);
    p.combo.set(-1, 0, 300);
    p.combo.set(0, 0, 300);
    p.combo.set(1, 0, 300);
    p.wait(310, 800);
    CHECK(p.fired == Names{"hold"});
  }
}

TEST_CASE("Combo group state held before the other symbol", "[combo]")
{
  Player p;
  const int zone = p.combo.group("zone", 4);
  p.combo.add("accent", "zone1&jabX+");
  p.combo.add("both", "6&zone2&A");

  // The jab arrives a long time after the zone, and again.
  p.combo.set(zone, 1, 0);
  p.event(p.jab, 1000);
  p.event(p.jab, 2000);
  CHECK(p.fired == Names{"accent", "accent"});

  // The zone is over.
  p.combo.set(zone, -1, 3000);
  p.event(p.jab, 3010);
  p.combo.set(zone, 2, 4000);
  p.event(p.jab, 5000);
  CHECK(p.fired.size() == 2);

  // A direction and a zone, held together, in any order.
  p.direction(6, 6000);
  p.press(p.A, 7000);
  p.release(p.A, 7010);
  CHECK(p.fired.back() == "both");
  p.combo.set(zone, 0, 8000);
  p.press(p.A, 9000);
  CHECK(p.fired.size() == 3);
  p.combo.set(zone, 2, 9040);
  p.update(9040);
  CHECK(p.fired.size() == 4);
}

TEST_CASE("Combo two states of one group joined by &", "[combo]")
{
  // They cannot last at the same time, so they have to follow each other fast.
  Player p;
  const int zone = p.combo.group("zone", 2);
  p.combo.add("roll", "4&6");
  p.combo.add("swipe", "zone0&zone1");

  p.direction(4, 0);
  p.direction(6, 500);
  p.combo.set(zone, 0, 0);
  p.combo.set(zone, 1, 1000);
  p.update(1000);
  CHECK(p.fired.empty());
  p.direction(4, 2000);
  p.direction(6, 2030);
  p.combo.set(zone, 0, 3000);
  p.combo.set(zone, 1, 3030);
  p.update(3030);
  CHECK(p.fired == Names{"roll", "swipe"});
}

TEST_CASE("Combo group follows the rules of the directions", "[combo]")
{
  // The same random inputs, as directions and as the states of a group.
  const int directions[] = {5, 2, 4, 6, 8};
  std::mt19937 random(164);
  int triggers = 0;
  for(int run = 0; run < 4000; run++)
  {
    Player a, b;
    a.combo.lenientDiagonals = b.combo.lenientDiagonals = false;
    a.combo.allowNoise = b.combo.allowNoise = random() % 2;
    a.combo.chargeMs = b.combo.chargeMs = 150;
    const int zone = b.combo.group("zone", 5, 0);

    for(const char* name : {"first", "second"})
    {
      std::string sequence, zones;
      const int steps = 1 + random() % 4;
      for(int i = 0; i < steps; i++)
      {
        const int state = random() % 5;
        const std::string digit = std::to_string(directions[state]);
        const std::string named = "zone" + std::to_string(state);
        const char* forms[][2] = {{"", ""}, {"", ""}, {"[", "]"}, {"", "&A"}, {"", "&jabX+"}};
        const auto& form = forms[random() % 5];
        sequence += " " + (form[0] + digit + form[1]);
        zones += " " + (form[0] + named + form[1]);
      }
      REQUIRE(a.combo.add(name, sequence.c_str()) >= 0);
      REQUIRE(b.combo.add(name, zones.c_str()) >= 0);
    }

    long t = 0;
    for(int i = 0; i < 40; i++)
    {
      t += random() % 4 == 0 ? random() % 260 : random() % 60;
      const int state = random() % 5;
      switch(random() % 5)
      {
        case 0:
          a.combo.press(a.A, t);
          b.combo.press(b.A, t);
          break;
        case 1:
          a.combo.release(a.A, t);
          b.combo.release(b.A, t);
          break;
        case 2:
          a.combo.event(a.jab, t);
          b.combo.event(b.jab, t);
          break;
        default:
          a.combo.direction(directions[state], t);
          b.combo.set(zone, state, t);
      }
      INFO("run " << run << " input " << i);
      REQUIRE(a.combo.update(t) == b.combo.update(t));
      REQUIRE(a.combo.index == b.combo.index);
      REQUIRE(a.combo.durationMs == b.combo.durationMs);
      REQUIRE(a.combo.progress == b.combo.progress);
      triggers += a.combo.trigger;
    }
  }
  CHECK(triggers > 2000);
}

TEST_CASE("Combo keeps the value of each step", "[combo]")
{
  Player p;

  SECTION("events, buttons and groups")
  {
    const int zone = p.combo.group("zone", 3);
    p.combo.add("phrase", "jabX+ > A > zone2 > jabX+");
    CHECK(p.combo.value(0) == 0.0);

    p.combo.event(p.jab, 0, 12.5);
    p.combo.press(p.A, 100, 0.3);
    p.combo.press(p.A, 110, 0.9); // still down, so it is not an input
    p.combo.set(zone, 2, 200, 0.7);
    p.event(p.jab, 300); // without a value
    REQUIRE(p.combo.trigger);
    CHECK(p.combo.value(0) == 12.5);
    CHECK(p.combo.value(1) == 0.3);
    CHECK(p.combo.value(2) == 0.7);
    CHECK(p.combo.value(3) == 1.0);
    CHECK(p.combo.value(4) == 0.0);
    CHECK(p.combo.value(1000) == 0.0);

    // They stay until the next trigger.
    p.combo.event(p.jab, 400, 3.0);
    p.update(400);
    CHECK(p.combo.value(0) == 12.5);
    p.combo.reset();
    CHECK(p.combo.value(0) == 0.0);
  }
  SECTION("the last symbol that arrived in s&t")
  {
    p.combo.add("together", "A&B > jabX+");
    p.combo.press(p.B, 0, 0.2);
    p.combo.press(p.A, 30, 0.6);
    p.event(p.jab, 100);
    REQUIRE(p.combo.trigger);
    CHECK(p.combo.value(0) == 0.6);
  }
  SECTION("a skipped diagonal")
  {
    p.combo.add("hadouken", "236A");
    p.direction(2, 0);
    p.direction(6, 50);
    p.combo.press(p.A, 100, 0.4);
    CHECK(p.combo.update(100));
    CHECK(p.combo.value(0) == 1.0);
    CHECK(p.combo.value(1) == 0.0);
    CHECK(p.combo.value(2) == 1.0);
    CHECK(p.combo.value(3) == 0.4);
  }
  SECTION("noise does not count")
  {
    p.combo.add("two", "A > B");
    p.combo.press(p.A, 0, 0.1);
    p.combo.event(p.jab, 50, 9.0);
    p.combo.press(p.B, 100, 0.2);
    CHECK(p.combo.update(100));
    CHECK(p.combo.value(0) == 0.1);
    CHECK(p.combo.value(1) == 0.2);
  }
  SECTION("a shorter command clears the steps it does not have")
  {
    p.combo.add("three", "A > B > jabX+");
    p.combo.add("one", "doubletap");
    p.combo.press(p.A, 0, 0.1);
    p.combo.press(p.B, 50, 0.2);
    p.combo.event(p.jab, 100, 0.3);
    CHECK(p.combo.update(100));
    CHECK(p.combo.value(2) == 0.3);
    p.combo.event(p.doubleTap, 1000, 0.5);
    CHECK(p.combo.update(1000));
    CHECK(p.combo.value(0) == 0.5);
    CHECK(p.combo.value(2) == 0.0);
  }
  SECTION("a command ignored by minInterval keeps the previous values")
  {
    p.combo.minInterval = 500;
    p.combo.add("one", "jabX+");
    p.combo.event(p.jab, 0, 0.1);
    CHECK(p.combo.update(0));
    p.combo.event(p.jab, 100, 0.2);
    CHECK_FALSE(p.combo.update(100));
    CHECK(p.combo.value(0) == 0.1);
  }
}

TEST_CASE("Combo values follow the inputs on random motions", "[combo]")
{
  // The value of each input is its position, so the values of a command tell
  // which inputs played it.
  std::mt19937 random(165);
  int triggers = 0;
  for(int run = 0; run < 4000; run++)
  {
    Player p;
    const int ids[] = {p.A, p.B, p.jab, p.doubleTap};
    const char* names[] = {"A", "B", "jabX+", "doubletap"};
    std::vector<int> steps(1 + random() % 6);
    std::string sequence;
    for(int& step : steps)
    {
      step = random() % 4;
      sequence += std::string(" ") + names[step];
    }
    REQUIRE(p.combo.add("command", sequence.c_str()) == 0);

    std::vector<int> played;
    long t = 0;
    for(int i = 0; i < 40; i++)
    {
      const int symbol = random() % 4;
      t += random() % 120;
      played.push_back(symbol);
      const double position = static_cast<double>(played.size());
      if(symbol < 2)
      {
        p.combo.press(ids[symbol], t, position);
        p.combo.release(ids[symbol], t);
      }
      else
        p.combo.event(ids[symbol], t, position);
      if(!p.combo.update(t))
        continue;

      triggers++;
      INFO("run " << run << " input " << i << sequence);
      double previous = 0.0;
      for(std::size_t k = 0; k < steps.size(); k++)
      {
        const double value = p.combo.value(k);
        REQUIRE(value > previous);
        REQUIRE(played[static_cast<std::size_t>(value) - 1] == steps[k]);
        previous = value;
      }
      REQUIRE(previous == position);
    }
  }
  CHECK(triggers > 2000);
}

namespace
{
// Direct reading of the rules for commands of single symbols, by trying every
// choice of inputs.
struct Input
{
  int symbol;
  long time;
};

bool chain(
    const std::vector<Input>& inputs, const std::vector<int>& steps, std::size_t step,
    std::size_t next, long last, bool noise, bool lenient, long gap, long window)
{
  if(step == 0)
    return true;
  const int wanted = steps[step - 1];
  for(std::size_t i = next; i-- > 0;)
  {
    if(inputs[next].time - inputs[i].time > gap || last - inputs[i].time > window)
      break;
    if(inputs[i].symbol == wanted
       && chain(inputs, steps, step - 1, i, last, noise, lenient, gap, window))
      return true;
    if(!noise && inputs[i].symbol != 5)
      break;
  }
  const bool diagonal = wanted == 1 || wanted == 3 || wanted == 7 || wanted == 9;
  return lenient && diagonal && step > 1
         && chain(inputs, steps, step - 1, next, last, noise, lenient, gap, window);
}
}

TEST_CASE("Combo agrees with an exhaustive search on random inputs", "[combo]")
{
  std::mt19937 random(160);
  int matches = 0;
  for(int run = 0; run < 4000; run++)
  {
    Combo combo;
    combo.allowNoise = random() % 2;
    combo.lenientDiagonals = random() % 2;
    combo.windowMs = 300 + random() % 300;

    const int alphabet[] = {2, 3, 5, 6};
    std::vector<int> steps(2 + random() % 4);
    std::string text;
    for(int& step : steps)
    {
      step = alphabet[random() % 4];
      text += static_cast<char>('0' + step);
    }
    REQUIRE(combo.add("command", text.c_str()) == 0);

    std::vector<Input> inputs;
    long t = 0;
    int current = 0;
    for(int i = 0; i < 12; i++)
    {
      int d = alphabet[random() % 4];
      if(d == current)
        continue;
      current = d;
      t += 1 + random() % 210;
      inputs.push_back({d, t});
      combo.direction(d, t);
      const bool expected
          = d == steps.back()
            && chain(
                inputs, steps, steps.size() - 1, inputs.size() - 1, t, combo.allowNoise,
                combo.lenientDiagonals, 200, static_cast<long>(combo.windowMs));
      INFO(text << " run " << run << " input " << i);
      REQUIRE(combo.update(t) == expected);
      if(expected)
      {
        matches++;
        break; // the inputs are used from here on
      }
    }
  }
  CHECK(matches > 200);
}
