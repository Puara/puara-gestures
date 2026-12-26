# Combo: recognizing sequences of inputs

`Combo` (`include/puara/descriptors/combo.h`) fires one trigger when the performer completes a registered sequence of inputs in time. A sequence can be a fighting-game motion (down, down-forward, forward, then a button, written `236A`) or any chain of symbols produced by other descriptors, such as a jab followed by a double tap (`jabX+ > doubletap`). `Numpad` (`include/puara/utils/numpad.h`) turns a stick or a D-pad into the directions that `Combo` reads. The headers document every member, and the same reference is on the [Doxygen site](https://puara.github.io/puara-gestures/).

## Notation

A command has a name and a sequence. Directions are written as the digits of a numeric keypad, seen from a player who faces right:

```
7 8 9      up-left    up       up-right
4 5 6      left       neutral  right
1 2 3      down-left  down     down-right
```

| Form | Meaning | Example |
|---|---|---|
| digits 1 to 9 | one direction step per digit | `236` |
| digits followed directly by a name | the directions, then that symbol | `236A` |
| a registered name | one step on that symbol | `A`, `jabX+`, `doubletap` |
| `>` or a space | separates two steps (both mean "then") | `jabX+ > doubletap` |
| `[s]` | the state symbol `s` held for at least `chargeMs` | `[4]6A`, `[2]8B` |
| `s&t` | `s` and `t` together, in any order (up to 4 symbols), or `t` while the direction or the group state `s` is held | `A&B`, `6&X` |
| digits followed by `+` | the same as `&` between the last direction and the next symbol | `6+A` reads as `6&A` |

A name starts with a letter or an underscore, and may contain letters, digits, `_`, `+`, `-`, and `.`. Because `+` belongs to names, `A+B` is the name of one symbol, and `A&B` is two symbols together.

`add()` returns the position of the command, or a negative error (`Combo::Error`) when it refuses the sequence:

| Error | Cause |
|---|---|
| `EmptySequence` | the sequence has no step |
| `SyntaxError` | the sequence does not follow the notation |
| `UnknownSymbol` | a name was not registered with `symbol()` or `group()` |
| `HoldOnEvent` | `[s]` on an event symbol |
| `TooLong` | more steps than the history holds, or more than 4 symbols joined by `&` |
| `DuplicateName` | another command has this name |
| `TooManyCommands` | the maximum number of commands (16 by default) is reached |

`remove(name)` deletes a command, and the commands after it move up one position. To replace a command, remove it and add the new one.

## Symbols

A symbol is an integer. The nine directions are the symbols 1 to 9, and `symbol(name, kind)` registers the others at setup. There are two kinds:

- **`Combo::State`** (the default) has a start and an end, such as a button. Report it with `press()` and `release()`. Both can be called on every loop, because only the changes count.
- **`Combo::Event`** has no duration, such as a jab, a double tap, or a sweep. Report it with `event()`, once each time it happens.

Report the stick or the D-pad with `direction()`. Then call `update()` once per loop, after all the inputs of that loop, and read the outputs:

```cpp
puara_gestures::Combo combo;
puara_gestures::utils::Numpad stick;
int A, B;

void setup()
{
  A = combo.symbol("A");
  B = combo.symbol("B");

  combo.add("shoryuken", "623A"); // registered first, so it wins over 236A
  combo.add("hadouken", "236A");
  combo.add("sonicboom", "[4]6A");
  combo.add("together", "A&B");
}

void loop()
{
  stick.update(readStickX(), readStickY());
  if(stick.changed)
    combo.direction(stick.value);

  readButtonA() ? combo.press(A) : combo.release(A);
  readButtonB() ? combo.press(B) : combo.release(B);

  combo.update();
  if(combo.trigger)
    playNote(combo.index, combo.speed);
}
```

Every method that reads the clock also accepts a time in milliseconds after its other arguments (`combo.press(A, timeMs)`, `combo.update(timeMs)`). Use the same clock for all of them.

### Symbols from other descriptors

The timing parameters apply to all the commands of a `Combo`, and their defaults suit a stick and buttons. Other descriptors report their gestures later. `Button`, for example, reports a double tap `countInterval` milliseconds (200 by default) after the last release, about half a second after the jab in the sequence below. Use a second `Combo` with longer limits for these gestures:

```cpp
puara_gestures::Combo phrases;
puara_gestures::Jab3D jab;
puara_gestures::Button button;
int jabRight, doubleTap;

void setup()
{
  phrases.gapMs = 800;
  phrases.windowMs = 1500;
  jabRight = phrases.symbol("jabX+", puara_gestures::Combo::Event);
  doubleTap = phrases.symbol("doubletap", puara_gestures::Combo::Event);
  phrases.add("jabdouble", "jabX+ > doubletap");
}

void loop()
{
  jab.update(readAcceleration());
  if(jab.x.trigger && jab.x.direction > 0)
    phrases.event(jabRight);

  button.update(readTouchButton());
  if(button.doubleTap)
    phrases.event(doubleTap);

  phrases.update();
  if(phrases.trigger)
    switchInstrument();
}
```

### Groups and zones

Some inputs are always in one state among several, such as the zones of a touch strip or the shapes of a hand. `group(name, states)` registers one symbol per state, numbered from 0, and `set()` reports the current one. A pressure, a distance, or the position of a finger can take part in a sequence this way, because `utils::Zones` divides its range into zones:

```cpp
puara_gestures::utils::Zones pressure(0.0, 1.0, 3);
int level;

void setup()
{
  level = combo.group("press", 3); // press0, press1, and press2
  combo.add("squeeze", "press0 > press1 > press2");
  combo.add("accent", "press2&A");
}

void loop()
{
  pressure.update(readPressure());
  combo.set(level, pressure.value);
  combo.update();
}
```

- A new state ends the previous one, and `set(level, -1)` ends it without starting another.
- A group follows the rules of the directions. In `press2&A`, A can come at any time while the pressure stays in zone 2.
- `group(name, states, neutral)` declares one state as neutral, such as a hand at rest. Like the direction 5, it never counts as noise when `allowNoise` is off.
- `group()` returns -1 when one of the names is already registered.

For two zones, `utils::SchmittTrigger` is simpler.

### Values

An input can carry a value, such as the pressure of a finger. Give it after the time, and read it for each step when the command fires:

```cpp
readButtonA() ? combo.press(A, combo.now(), readPressure()) : combo.release(A);

combo.update();
if(combo.trigger)
  playNote(combo.index, combo.value(1)); // value of the second step
```

`value(step)` counts the steps from 0. It returns 1 for an input without a value and for a direction, and 0 for a diagonal that the performer skipped. In `s&t`, it is the value of the last symbol that arrived. The values do not take part in the recognition. For a command that needs a strong touch, register two symbols (`softTouch` and `hardTouch`). `Jab` and `Impact` are still measuring their intensity when they detect a gesture, so call `event()` a few milliseconds later to give it as a value.

### Numpad

`update(x, y)` reads a stick, and `update(up, down, left, right)` reads four buttons. `value` is the direction, and `changed` is true when the last update produced a new one.

| Parameter | Default | Meaning |
|---|---|---|
| `deadzone` | 0.5 | distance from the centre below which the direction is 5 |
| `hysteresisRatio` | 0.2 | share of `deadzone` that the stick has to go back to return to 5 (below 0.4 by default) |
| `hysteresisDeg` | 10 | degrees past the edge of a direction before it changes |
| `invertY` | true | a negative Y means up, as in SDL and most gamepad APIs |
| `mirror` | false | swaps left and right |

## Timing

| Parameter | Default | Meaning |
|---|---|---|
| `gapMs` | 200 | longest pause between two steps |
| `windowMs` | 600 | longest duration of a whole command |
| `chargeMs` | 800 | shortest duration of a hold `[s]` |
| `simultaneousMs` | 50 | longest time between the symbols of `s&t` |
| `minInterval` | 0 | time after a trigger during which completed commands are ignored |

These defaults are starting points to tune by playing, and they apply to all the commands of a `Combo`. The rules below define when each step happens:

- A direction or a button counts from the moment it starts. How long it lasts matters only in a hold.
- Symbols joined by `&` count from the last one to arrive. Each of them has to start within `simultaneousMs` of that moment, except a direction or a group state that is still held. `6&A` therefore fires when the stick and the button move together, and also each time A goes down while the stick stays on 6. A button held from before does not count, so `A&B` always needs both presses within 50 ms.
- A hold counts from the moment it ends, or from the next step when the button is still down at that time (`[A]B`).
- The time spent in holds is left out of `windowMs`, `durationMs`, and `speed`, so a charge can last as long as the performer wants.
- A command that ends with a hold (`236[A]`) fires when the hold reaches `chargeMs`, while the button is still down.

## Leniency and priority

- **`allowNoise`** (true by default) accepts other inputs between the steps, so `2136A` fires `236A`. When it is false, the steps have to follow each other. The neutral direction and the neutral state of a group never count as noise, so the dash `66` fires from 6, 5, 6 in both cases.
- **`lenientDiagonals`** (true by default) accepts a motion that skips a diagonal, so `26A` fires `236A`. The first and the last steps of a command are always required. Without this rule, `3A` would fire on A alone.
- With `lenientDiagonals` on, a diagonal also charges both directions it contains (1 charges `[4]` and `[2]`). The charge goes on while the stick moves between 1, 4, and 7.
- **The order of registration decides** between commands completed by the same input. The input `6236A` contains both `623A` and `236A`, and the one registered first fires.
- **An input is used once.** The inputs of a command that fired cannot take part in another one. A direction held for longer than `simultaneousMs` before the other symbols of `s&t` is a condition of the command, so it stays available: `4&B` can fire during the charge of `[4]6A` without breaking it.
- **A single direction step needs its own input.** `66+A` needs two presses of 6, and holding 6 once before A does not fire it.
- **One command fires per update.** When two commands complete in the same loop with different inputs, the second one fires on the next `update()`.

## Outputs

| Member | Meaning | Musical use |
|---|---|---|
| `trigger` | true for the one update in which a command fired | play a note or a chord, start a section |
| `index` | position of the last command that fired, -1 before the first one | choose the note or the chord |
| `name()` | name of that command | logging and display |
| `count` | triggers since `reset()` | count rounds |
| `durationMs` | time from the first to the last step, without the holds | |
| `speed` | `1 - durationMs / windowMs`, from 0 to 1 | velocity (a fast motion plays louder) |
| `value(step)` | value of one step of the last command that fired (see Values) | velocity of each note of a chord |
| `progress` | largest part completed among the commands that can still be finished, from 0 to 1 | a crescendo while the motion builds up |
| `progressIndex` | command that `progress` describes, -1 when there is none | |

`index`, `durationMs`, `speed`, and `value()` stay the same until the next trigger. A command of one step always has a `speed` of 1. `progress` counts the steps already played, is 1 on the update of the trigger, and returns to 0 as soon as no command can be finished in time.

## Examples

| Command | Gesture |
|---|---|
| `236A` | quarter circle forward and a button (hadouken) |
| `623A` | forward, down, down-forward, and a button (shoryuken) |
| `[4]6A` | hold back, then forward and a button (sonic boom) |
| `66` | dash (forward twice) |
| `A&B` | two buttons together |
| `236[A]` | a motion, then a button held down |
| `A > A > B` | a rhythm on two buttons |
| `jabX+ > jabX-` | a jab to one side, then to the other (with a longer `gapMs`) |
| `sweepUp > [touch] > sweepDown` | an arm that rises, a sensor held, and an arm that drops (with a longer `gapMs`) |

The Arduino example `examples/arduino/descriptors/combo/combo.ino` reads four direction buttons and one action button. `examples/arduino/descriptors/comboZones/comboZones.ino` reads a touch strip and a button, with a group and values.

## Limits

- A command fires as soon as its last step arrives. When a command is the beginning of another one (`236` and `236A`), the short one fires first and uses the inputs, so the long one never fires.
- For the same reason, a command on `A` fires before `A&B` when A goes down first. Give a single button its own command only when it is not part of `A&B`.
- The motion `236A` also contains `6+A`, because the stick is on 6 when A goes down. Register the longer command first.
- The history keeps 64 inputs by default. The inputs that ended first leave first, so a direction or a button still held stays in memory. `Combo(historySize, maxCommands)` changes the size of the history and the number of commands.
- With the default sizes, a `Combo` takes about 8.5 kB on a 64-bit computer. The constructor, `symbol()`, `group()`, and `add()` allocate memory. The methods called in the loop do not.
- `Combo` cannot tell how long an `Event` lasted. Use `press()` and `release()` for an input that has a duration.
- When the time passed to the methods goes back (a score that loops), the inputs from before the jump are dropped, and a state still held counts from the new time.
