/**
 * @file combo.h
 * @brief Recognize timed sequences of discrete inputs.
 * @see https://github.com/Puara/puara-gestures
 * @author Société des Arts Technologiques (SAT) - https://sat.qc.ca
 * @author Input Devices and Music Interaction Laboratory (IDMIL) - https://www.idmil.org
 * @author Edu Meneses (2026) - https://www.edumeneses.com
 */
#pragma once

#include <puara/utils.h>

#include <boost/circular_buffer.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace puara_gestures
{

/**
 * @class Combo
 * @brief One trigger each time the performer completes a registered sequence
 * of inputs in time, such as a fighting-game motion or a jab followed by a
 * double tap.
 *
 * @details
 * Combo reads symbols. The nine directions of a numeric keypad are the
 * symbols 1 to 9 (5 is neutral, see `utils::Numpad`), and `symbol()`
 * registers any other one: a button, a jab, a tap, a sweep. The caller pushes
 * them when they happen with `direction()`, `press()`, `release()` and
 * `event()`, then calls `update()` once per loop and reads `trigger`.
 *
 * A command is a name and a sequence of steps:
 *
 * | Form | Meaning | Example |
 * |---|---|---|
 * | digits 1 to 9 | one direction per digit | `236` |
 * | digits followed by a name | the directions, then that symbol | `236A` |
 * | a registered name | that symbol | `A`, `jabX+` |
 * | `>` or a space | "then" | `jabX+ > doubletap` |
 * | `[s]` | `s` held for at least `chargeMs` | `[4]6A` |
 * | `s&t` | `s` and `t` together, in any order, or `t` while the direction `s` is held | `A&B`, `6&A` |
 * | digits followed by `+` | the same as `&` | `6+A` |
 *
 * Example:
 * @code{.cpp}
 * puara_gestures::Combo combo;
 * puara_gestures::utils::Numpad stick;
 * int A;
 *
 * void setup()
 * {
 *   A = combo.symbol("A");
 *   combo.add("shoryuken", "623A"); // registered first, so it wins over 236A
 *   combo.add("hadouken", "236A");
 *   combo.add("sonicboom", "[4]6A");
 * }
 *
 * void loop()
 * {
 *   stick.update(readStickX(), readStickY());
 *   if(stick.changed)
 *     combo.direction(stick.value);
 *   if(readButton())
 *     combo.press(A);
 *   else
 *     combo.release(A);
 *
 *   combo.update();
 *   if(combo.trigger)
 *     play_note(combo.index, combo.speed);
 * }
 * @endcode
 *
 * A command fires on its last step. Commands are tried in the order of their
 * registration, and the inputs of a command that fired cannot take part in
 * another one. When two commands complete in the same loop with different
 * inputs, the second one fires on the next `update()`.
 *
 * `docs/combo.md` describes the notation, the timing rules and their limits.
 *
 * @note The constructor, `symbol()` and `add()` allocate memory. The methods
 * called in the loop do not.
 *
 * @ingroup puara_gestures_descriptors
 */
class Combo
{
public:
  /** @brief What a symbol describes. */
  enum Kind
  {
    State, ///< Has a start and an end, such as a button (`press()` and `release()`).
    Event  ///< Has no duration, such as a jab or a double tap (`event()`).
  };

  /** @brief Values returned by `add()` when it refuses a command. */
  enum Error
  {
    EmptySequence = -1,  ///< The sequence has no step.
    SyntaxError = -2,    ///< The sequence does not follow the notation.
    UnknownSymbol = -3,  ///< The sequence uses a name that `symbol()` did not register.
    HoldOnEvent = -4,    ///< `[s]` needs a `State` symbol.
    TooLong = -5,        ///< More steps than the history holds, or more than 4 symbols joined by `&`.
    DuplicateName = -6,  ///< Another command has this name.
    TooManyCommands = -7 ///< The maximum number of commands is reached.
  };

  /**
   * @brief Longest pause between two steps, in milliseconds.
   *
   * The default suits a stick and buttons. Descriptors that report a gesture
   * after it ends (`Button::doubleTap`) need a longer pause, in a Combo of
   * their own.
   */
  unsigned long gapMs = 200;

  /**
   * @brief Longest duration of a whole command, in milliseconds. The time
   * spent in the holds (`[s]`) is not counted.
   */
  unsigned long windowMs = 600;

  /** @brief Shortest duration of a hold (`[s]`), in milliseconds. */
  unsigned long chargeMs = 800;

  /**
   * @brief Longest time between the symbols of `s&t`, in milliseconds. A
   * direction that is still held when the last one arrives can be older.
   */
  unsigned long simultaneousMs = 50;

  /**
   * @brief Accept other inputs between the steps of a command.
   *
   * When false, the steps have to follow each other in the input. The neutral
   * direction (5) is always accepted between two steps.
   */
  bool allowNoise = true;

  /**
   * @brief Accept a motion that skips a diagonal (`26A` for `236A`), and let a
   * diagonal charge both directions it contains (1 charges `[4]` and `[2]`).
   *
   * The first and the last steps of a command are always required.
   */
  bool lenientDiagonals = true;

  /**
   * @brief Minimum time between two triggers, in milliseconds. A command
   * completed during that time is ignored.
   */
  unsigned long minInterval = 0;

  /** @brief True only on the update where a command fires. */
  bool trigger = false;

  /**
   * @brief Position of the last command that fired in the order of
   * registration, starting at 0, or -1 before the first one.
   */
  int index = -1;

  /** @brief Number of commands fired since construction or `reset()`. */
  unsigned int count = 0;

  /**
   * @brief Time from the first to the last step of the last command that
   * fired, in milliseconds, without the holds.
   */
  unsigned long durationMs = 0;

  /**
   * @brief Speed of the last command that fired, from 0 (it took `windowMs`)
   * to 1. A command of one step always gives 1.
   */
  double speed = 0.0;

  /**
   * @brief Largest part completed among the commands that can still be
   * finished, from 0 to 1. It is 1 on the update where a command fires.
   */
  double progress = 0.0;

  /** @brief Position of the command that `progress` describes, -1 when there is none. */
  int progressIndex = -1;

  /**
   * @brief Construct a Combo without any command.
   * @param historySize Number of inputs kept in memory. The inputs that ended
   * leave first, so a direction or a button still held stays.
   * @param maxCommands Number of commands that `add()` accepts.
   */
  explicit Combo(std::size_t historySize = 64, std::size_t maxCommands = 16)
      : maximumCommands(maxCommands)
      , history(std::max<std::size_t>(historySize, 1))
      , cells(2 * history.capacity())
      , maskWords((history.capacity() + 31) / 32)
      , masks((2 * history.capacity() + 1) * maskWords)
  {
    commands.reserve(maximumCommands);
  }

  /**
   * @brief Register a symbol. Call it at setup and keep the result.
   *
   * A name starts with a letter or an underscore, and may contain letters,
   * digits, `_`, `+`, `-` and `.`. A name that is already registered returns
   * the same id and keeps its kind.
   *
   * @param name Name of the symbol in the commands.
   * @param kind `State` for a button, `Event` for an input without duration.
   * @return The id to give to `press()`, `release()` and `event()`, or -1 when
   * the name is not valid.
   */
  int symbol(const char* name, Kind kind = State)
  {
    if(name == nullptr || nameEnd(name) == name || *nameEnd(name) != '\0')
      return -1;
    const int known = findSymbol(name, nameEnd(name));
    if(known >= 0)
      return known;
    symbols.push_back({name, kind, false});
    return firstNamedId + static_cast<int>(symbols.size()) - 1;
  }

  /**
   * @brief Register a command. The commands registered first have priority.
   * @param name Name of the command, unique in this Combo.
   * @param sequence Steps of the command (see the class description).
   * @return The position of the command (the value `index` takes when it
   * fires), or a negative `Error`. The other commands are left untouched.
   */
  int add(const char* name, const char* sequence)
  {
    if(name == nullptr)
      name = "";
    if(findCommand(name) >= 0)
      return DuplicateName;
    if(commands.size() >= maximumCommands)
      return TooManyCommands;

    Command command{name, {}, false};
    const int error = parse(sequence, command);
    if(error != 0)
      return error;
    commands.push_back(std::move(command));
    return static_cast<int>(commands.size()) - 1;
  }

  /**
   * @brief Delete a command. The commands registered after it move up one
   * position, and `index` and `progressIndex` follow them.
   * @param name Name given to `add()`.
   * @return False when no command has this name.
   */
  bool remove(const char* name)
  {
    const int position = name == nullptr ? -1 : findCommand(name);
    if(position < 0)
      return false;
    commands.erase(commands.begin() + position);
    for(int* reference : {&index, &progressIndex})
    {
      if(*reference == position)
        *reference = -1;
      else if(*reference > position)
        (*reference)--;
    }
    if(progressIndex < 0)
      progress = 0.0;
    return true;
  }

  /** @brief Name of the last command that fired, or an empty string. */
  const char* name() const { return index < 0 ? "" : commands[index].name.c_str(); }

  /** @brief Report the current numpad direction, timed with the library clock. */
  void direction(int value) { direction(value, now()); }

  /**
   * @brief Report the current numpad direction. A repeated value is ignored.
   * @param value Direction from 1 to 9 (5 is neutral). Other values are ignored.
   * @param timeMs Time of the input, in milliseconds.
   */
  void direction(int value, long timeMs)
  {
    advance(timeMs);
    if(!isDirection(value) || value == currentDirection)
      return;
    if(currentDirection != 0)
      finish(currentDirection, timeMs);
    currentDirection = value;
    push(value, timeMs, true);
  }

  /** @brief Report that a symbol is pressed, timed with the library clock. */
  void press(int id) { press(id, now()); }

  /**
   * @brief Report that a `State` symbol is pressed. It can be called on every
   * loop while the button is down, and only the first call counts.
   * @param id Id returned by `symbol()`. Other values are ignored.
   * @param timeMs Time of the input, in milliseconds.
   */
  void press(int id, long timeMs)
  {
    advance(timeMs);
    if(!isNamed(id) || symbols[id - firstNamedId].pressed)
      return;
    symbols[id - firstNamedId].pressed = true;
    push(id, timeMs, true);
  }

  /** @brief Report that a symbol is released, timed with the library clock. */
  void release(int id) { release(id, now()); }

  /**
   * @brief Report that a `State` symbol is released. It can be called on every
   * loop while the button is up.
   * @param id Id returned by `symbol()`. Other values are ignored.
   * @param timeMs Time of the input, in milliseconds.
   */
  void release(int id, long timeMs)
  {
    advance(timeMs);
    if(!isNamed(id) || !symbols[id - firstNamedId].pressed)
      return;
    symbols[id - firstNamedId].pressed = false;
    finish(id, timeMs);
  }

  /** @brief Report an `Event` symbol, timed with the library clock. */
  void event(int id) { event(id, now()); }

  /**
   * @brief Report an `Event` symbol. Call it once each time the event happens.
   * @param id Id returned by `symbol()`. Other values are ignored.
   * @param timeMs Time of the input, in milliseconds.
   */
  void event(int id, long timeMs)
  {
    advance(timeMs);
    if(isNamed(id))
      push(id, timeMs, false);
  }

  /** @brief Look for a completed command, timed with the library clock. */
  bool update() { return update(now()); }

  /**
   * @brief Look for a completed command. Call it once per loop, after the
   * inputs of that loop.
   *
   * Use this overload for recorded data, a host clock, or tests, and give the
   * same clock to the inputs. When the time goes back (a host transport that
   * loops), the history and `minInterval` start again, and the states still
   * held count from that time.
   *
   * @param timeMs Current time, in milliseconds.
   * @return The value of `trigger`.
   */
  bool update(long timeMs)
  {
    advance(timeMs);
    trigger = false;
    progress = 0.0;
    progressIndex = -1;

    std::size_t position = 0;
    while(position < commands.size())
    {
      const Match match = evaluate(position, timeMs);
      if(match.cell < 0)
      {
        position++;
        continue;
      }

      consume(match.cell);
      if(tooSoon(match.time))
      {
        // The inputs of an ignored command are used up, so the progress of
        // the commands already evaluated may have changed.
        progress = 0.0;
        progressIndex = -1;
        position = 0;
        continue;
      }

      trigger = true;
      index = static_cast<int>(position);
      count++;
      durationMs = static_cast<unsigned long>(match.duration);
      speed = match.duration == 0 ? 1.0
                                  : 1.0
                                        - static_cast<double>(durationMs)
                                              / static_cast<double>(windowMs);
      progress = 1.0;
      progressIndex = index;
      lastTrigger = match.time;
      intervalRunning = true;
      break;
    }

    // After a trigger, the inputs left are tested again on the next update.
    if(!trigger && untested)
    {
      untested = false;
      for(Occurrence& occurrence : history)
      {
        occurrence.started = false;
        occurrence.ended = false;
      }
    }
    return trigger;
  }

  /** @brief Clear the inputs, the outputs and the count, keeping the symbols, the commands and the configuration. */
  void reset()
  {
    trigger = false;
    index = -1;
    count = 0;
    durationMs = 0;
    speed = 0.0;
    progress = 0.0;
    progressIndex = -1;
    history.clear();
    for(Symbol& symbol : symbols)
      symbol.pressed = false;
    currentDirection = 0;
    untested = false;
    intervalRunning = false;
    lastTime = std::numeric_limits<long>::min();
    lastInput = 0;
    firstUntested = 0;
    lastTrigger = 0;
  }

private:
  static constexpr int neutral = 5;
  static constexpr int firstNamedId = 10;
  static constexpr std::size_t symbolsPerStep = 4;

  struct Symbol
  {
    std::string name;
    Kind kind;
    bool pressed;
  };

  struct Step
  {
    std::array<int, symbolsPerStep> symbols{};
    std::size_t size = 0;
    bool hold = false;
  };

  struct Command
  {
    std::string name;
    std::vector<Step> steps;
    bool hasHold;
  };

  /** One input. Directions and pressed buttons are active until they end. */
  struct Occurrence
  {
    int symbol;
    long start;
    long end;
    bool active;
    bool used;    ///< Took part in a command that fired.
    bool started; ///< Started since the last tested update.
    bool ended;   ///< Ended since the last tested update.
  };

  /** Occurrences that satisfy one step. */
  struct Span
  {
    int first;  ///< Oldest occurrence, -1 when the step does not match.
    long start; ///< Time of the step, or start of the hold.
    int held;   ///< Direction already held in `s&t`, -1 when there is none.
  };

  /**
   * Best way to satisfy the steps up to `step` with a last input at a given
   * occurrence. The holds move `origin` forward by their duration, so the
   * time from `origin` to the end is the duration of the chain without them.
   *
   * Each occurrence has two cells, because one input can hold a step and also
   * be the next one: the occurrence i has the cell i for a step without hold,
   * and the cell i + capacity for a hold.
   */
  struct Cell
  {
    long origin = 0;
    long start = 0; ///< Time of the last step, or start of its hold.
    int step = -1;  ///< -1 when there is no chain.
  };

  struct Match
  {
    int cell = -1;
    long time = 0;
    long duration = 0;
  };

  static long now()
  {
    return static_cast<long>(puara_gestures::utils::getCurrentTimeMilliseconds());
  }

  static bool within(long elapsed, unsigned long limit)
  {
    return elapsed <= 0 || static_cast<unsigned long>(elapsed) <= limit;
  }

  static bool isDirection(int id) { return id >= 1 && id <= 9; }

  bool isNamed(int id) const
  {
    return id >= firstNamedId
           && static_cast<std::size_t>(id - firstNamedId) < symbols.size();
  }

  // Notation

  static bool isSpace(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
  static bool isDigit(char c) { return c >= '0' && c <= '9'; }

  static const char* skipSpaces(const char* text)
  {
    while(isSpace(*text))
      text++;
    return text;
  }

  /** End of the name that starts at `text`, or `text` when there is none. */
  static const char* nameEnd(const char* text)
  {
    const auto isLetter = [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    if(!isLetter(*text))
      return text;
    while(isLetter(*text) || isDigit(*text) || *text == '+' || *text == '-'
          || *text == '.')
      text++;
    return text;
  }

  int findSymbol(const char* begin, const char* end) const
  {
    const std::size_t length = static_cast<std::size_t>(end - begin);
    for(std::size_t i = 0; i < symbols.size(); i++)
      if(symbols[i].name.compare(0, std::string::npos, begin, length) == 0)
        return firstNamedId + static_cast<int>(i);
    return -1;
  }

  int findCommand(const char* name) const
  {
    for(std::size_t i = 0; i < commands.size(); i++)
      if(commands[i].name == name)
        return static_cast<int>(i);
    return -1;
  }

  /** Reads one digit or one name and moves `text` past it. */
  int readSymbol(const char*& text, int& id) const
  {
    if(isDigit(*text))
    {
      id = *text++ - '0';
      return id == 0 ? SyntaxError : 0;
    }
    const char* end = nameEnd(text);
    if(end == text)
      return SyntaxError;
    id = findSymbol(text, end);
    text = end;
    return id < 0 ? UnknownSymbol : 0;
  }

  int parse(const char* text, Command& command) const
  {
    if(text == nullptr)
      return EmptySequence;
    text = skipSpaces(text);
    if(*text == '\0')
      return EmptySequence;

    while(*text != '\0')
    {
      if(command.steps.size() == history.capacity())
        return TooLong;

      Step step;
      const int error = *text == '[' ? readHold(text, step) : readTogether(text, step);
      if(error != 0)
        return error;
      command.steps.push_back(step);
      command.hasHold = command.hasHold || step.hold;

      text = skipSpaces(text);
      if(*text == '>')
      {
        text = skipSpaces(text + 1);
        if(*text == '\0')
          return SyntaxError;
      }
    }
    return 0;
  }

  /** Reads `[s]`. */
  int readHold(const char*& text, Step& step) const
  {
    text = skipSpaces(text + 1);
    int id = 0;
    const int error = readSymbol(text, id);
    if(error != 0)
      return error;
    text = skipSpaces(text);
    if(*text != ']')
      return SyntaxError;
    text++;
    if(isNamed(id) && symbols[id - firstNamedId].kind == Event)
      return HoldOnEvent;
    step.symbols[0] = id;
    step.size = 1;
    step.hold = true;
    return 0;
  }

  /** Reads one symbol, or several joined by `&` (or by `+` after a digit). */
  int readTogether(const char*& text, Step& step) const
  {
    while(true)
    {
      const bool digit = isDigit(*text);
      int id = 0;
      const int error = readSymbol(text, id);
      if(error != 0)
        return error;
      if(step.size == symbolsPerStep)
        return TooLong;
      if(positionIn(step, id) >= 0)
        return SyntaxError;
      step.symbols[step.size++] = id;

      if(!digit || *text != '+')
      {
        const char* next = skipSpaces(text);
        if(*next != '&')
          return 0;
        text = next;
      }
      text = skipSpaces(text + 1);
    }
  }

  // Inputs

  /** Follows the clock, and starts the history again when the time goes back. */
  void advance(long timeMs)
  {
    if(timeMs < lastTime)
    {
      std::size_t kept = 0;
      for(std::size_t i = 0; i < history.size(); i++)
      {
        if(!history[i].active)
          continue;
        history[kept] = history[i];
        history[kept].start = timeMs;
        history[kept].started = false;
        kept++;
      }
      history.erase_end(history.size() - kept);
      intervalRunning = false;
      lastInput = timeMs;
      firstUntested = timeMs;
    }
    lastTime = timeMs;
  }

  void push(int id, long timeMs, bool active)
  {
    if(history.full())
    {
      // Drops the input that ended first, and keeps the states still held.
      const auto oldestEnd = std::min_element(
          history.begin(), history.end(), [](const Occurrence& a, const Occurrence& b) {
            return a.active == b.active ? !a.active && a.end < b.end : b.active;
          });
      if(!oldestEnd->active)
        history.rerase(oldestEnd);
    }
    history.push_back({id, timeMs, timeMs, active, false, true, false});
    if(!untested)
      firstUntested = timeMs;
    untested = true;
    lastInput = timeMs;
  }

  void finish(int id, long timeMs)
  {
    for(std::size_t i = history.size(); i-- > 0;)
    {
      if(history[i].symbol != id || !history[i].active)
        continue;
      history[i].active = false;
      history[i].end = timeMs;
      history[i].ended = true;
      if(!untested)
        firstUntested = timeMs;
      untested = true;
      lastInput = timeMs;
      return;
    }
  }

  bool tooSoon(long timeMs) const
  {
    return intervalRunning && minInterval > 0
           && (timeMs < lastTrigger
               || static_cast<unsigned long>(timeMs - lastTrigger) < minInterval);
  }

  // Matching

  static int positionIn(const Step& step, int id)
  {
    for(std::size_t i = 0; i < step.size; i++)
      if(step.symbols[i] == id)
        return static_cast<int>(i);
    return -1;
  }

  /** True when a hold on `target` lasts while the input is `id`. */
  bool charges(int id, int target) const
  {
    if(id == target)
      return true;
    if(!lenientDiagonals || !isDirection(id))
      return false;
    const int column = (id - 1) % 3;
    const int row = (id - 1) / 3;
    switch(target)
    {
      case 2:
        return row == 0;
      case 4:
        return column == 0;
      case 6:
        return column == 2;
      case 8:
        return row == 2;
      default:
        return false;
    }
  }

  /** True for a diagonal between two other steps, which the input may skip. */
  bool optional(const Command& command, std::size_t k) const
  {
    const Step& step = command.steps[k];
    const int id = step.symbols[0];
    return lenientDiagonals && k > 0 && k + 1 < command.steps.size() && !step.hold
           && step.size == 1 && (id == 1 || id == 3 || id == 7 || id == 9);
  }

  std::uint32_t* mask(int cell) { return &masks[cell * maskWords]; }

  static void mark(std::uint32_t* bits, int i) { bits[i / 32] |= 1u << (i % 32); }

  static bool marked(const std::uint32_t* bits, int i)
  {
    return (bits[i / 32] & (1u << (i % 32))) != 0;
  }

  /**
   * True when a step whose newest input is `last` directly follows the input
   * `from`. The inputs of the step are in `bits`, except a direction held from
   * before.
   */
  bool adjacent(int from, int last, const std::uint32_t* bits, int held) const
  {
    if(allowNoise)
      return true;
    for(int i = from + 1; i < last; i++)
      if(i != held && history[i].symbol != neutral && !marked(bits, i))
        return false;
    return true;
  }

  /**
   * True when the step k, whose newest input is `from`, can still be followed
   * by the next one. An input that already belongs to a next `s&t` does not
   * count as noise.
   */
  bool open(const Command& command, std::size_t k, int from) const
  {
    if(allowNoise)
      return true;
    std::size_t next = k + 1;
    while(next < command.steps.size() && optional(command, next))
      next++;
    const bool together
        = next < command.steps.size() && command.steps[next].size > 1;
    const int size = static_cast<int>(history.size());
    for(int i = from + 1; i < size; i++)
      if(history[i].symbol != neutral
         && !(together && positionIn(command.steps[next], history[i].symbol) >= 0))
        return false;
    return true;
  }

  /** Direction of the step that is held when the input `last` starts, or -1. */
  int heldDirection(const Step& step, int last) const
  {
    if(step.size == 1 || isDirection(history[last].symbol))
      return -1;
    for(int i = last - 1; i >= 0; i--)
      if(isDirection(history[i].symbol))
        return positionIn(step, history[i].symbol) < 0 ? -1 : i;
    return -1;
  }

  /** Matches one step with `last` as its newest input, and marks the inputs in `bits`. */
  Span match(const Step& step, int last, std::uint32_t* bits) const
  {
    const Span none{-1, 0, -1};
    const Occurrence& newest = history[last];
    if(newest.used)
      return none;

    if(step.hold)
    {
      const int target = step.symbols[0];
      if(!charges(newest.symbol, target))
        return none;
      std::fill_n(bits, maskWords, 0u);
      mark(bits, last);
      int first = last;
      if(isDirection(target))
      {
        // The charge goes on while the stick moves between directions that
        // contain the target.
        for(int i = last - 1; i >= 0; i--)
        {
          if(!isDirection(history[i].symbol))
          {
            if(allowNoise)
              continue;
            break;
          }
          if(!charges(history[i].symbol, target))
            break;
          if(history[i].used)
            return none;
          mark(bits, i);
          first = i;
        }
      }
      return {first, history[first].start, -1};
    }

    if(positionIn(step, newest.symbol) < 0)
      return none;
    std::fill_n(bits, maskWords, 0u);
    std::size_t found = 0;
    std::array<bool, symbolsPerStep> seen{};

    // A direction held from before is a condition. It is marked (and used by
    // the command) only when it was played together with the other symbols.
    const int held = heldDirection(step, last);
    if(held >= 0)
    {
      seen[positionIn(step, history[held].symbol)] = true;
      found++;
      if(within(newest.start - history[held].start, simultaneousMs))
        mark(bits, held);
    }

    for(int i = last; i >= 0; i--)
    {
      if(i == held)
        continue;
      if(!within(newest.start - history[i].start, simultaneousMs))
        break;
      const int position = positionIn(step, history[i].symbol);
      if(position >= 0 && !seen[position] && !history[i].used)
      {
        seen[position] = true;
        mark(bits, i);
        if(++found == step.size)
          return {i, newest.start, held};
      }
      else if(!allowNoise && history[i].symbol != neutral)
        break;
    }
    return none;
  }

  int capacity() const { return static_cast<int>(history.capacity()); }
  bool isHold(int cell) const { return cell >= capacity(); }
  const Occurrence& input(int cell) const { return history[cell % capacity()]; }

  /** End of the step of a cell, or `timeMs` for a hold that goes past it. */
  long endAt(int cell, long timeMs) const
  {
    if(!isHold(cell))
      return std::min(cells[cell].start, timeMs);
    return input(cell).active ? timeMs : std::min(input(cell).end, timeMs);
  }

  /** True when the step of a cell is complete at the time `timeMs`. */
  bool completeAt(int cell, long timeMs) const
  {
    const long start = cells[cell].start;
    return !isHold(cell)
           || (timeMs >= start
               && static_cast<unsigned long>(endAt(cell, timeMs) - start) >= chargeMs);
  }

  /** Origin of the chain after the step of a cell, see `Cell`. */
  long originAfter(int cell, long timeMs) const
  {
    const Cell& chain = cells[cell];
    return isHold(cell) ? chain.origin + (endAt(cell, timeMs) - chain.start)
                        : chain.origin;
  }

  /**
   * Replaces the chains of the first k steps by those of the first k + 1. The
   * loop goes from the newest input to the oldest, so the cells before
   * `last` still describe the previous step. Returns false when no chain is
   * left.
   */
  bool extend(const Command& command, std::size_t k)
  {
    const Step& step = command.steps[k];
    const bool skippable = optional(command, k);
    const int size = static_cast<int>(history.size());
    std::uint32_t* current = mask(2 * capacity());

    // Newest chains that can come before the step. The best one is always the
    // newest, and both indices only go down.
    int plain = size - 1;
    int held = size - 1;
    bool any = false;

    for(int last = size - 1; last >= oldest; last--)
    {
      Cell next;
      const Span span = match(step, last, current);
      if(span.first >= 0 && k == 0)
      {
        next = {span.start, span.start, 0};
      }
      else if(span.first >= 0)
      {
        // A held direction cannot be the previous step too, so 66+A needs two
        // presses of 6.
        const auto available = [&](int i, int cell) {
          return cells[cell].step >= 0
                 && (i != span.held || command.steps[cells[cell].step].size > 1);
        };
        plain = std::min(plain, span.first - 1);
        while(plain >= oldest && !available(plain, plain))
          plain--;
        held = std::min(held, span.first - 1);
        while(held >= oldest
              && (!available(held, held + capacity())
                  || !completeAt(held + capacity(), span.start)))
          held--;

        int source = -1;
        for(const bool hold : {false, true})
        {
          const int candidate = hold ? held : plain;
          const int cell = hold ? held + capacity() : plain;
          if(candidate < oldest
             || !within(span.start - endAt(cell, span.start), gapMs)
             || !adjacent(candidate, last, current, span.held))
            continue;
          const long origin = originAfter(cell, span.start);
          if(source < 0 || origin > next.origin)
          {
            source = cell;
            next = {origin, span.start, static_cast<int>(k)};
          }
        }
        if(source >= 0)
          for(std::size_t word = 0; word < maskWords; word++)
            current[word] |= mask(source)[word];
      }

      // The chains that skip this step stay, unless the input also gives a
      // chain that includes it and has a shorter duration.
      const int cell = step.hold ? last + capacity() : last;
      const int other = step.hold ? last : last + capacity();
      if(!skippable)
        cells[cell].step = cells[other].step = -1;
      if(next.step >= 0 && (cells[cell].step < 0 || next.origin >= cells[cell].origin))
      {
        cells[cell] = next;
        std::copy_n(current, maskWords, mask(cell));
      }
      any = any || cells[cell].step >= 0 || cells[other].step >= 0;
    }
    return any;
  }

  /** Updates `progress` with the chains that end at the step k and can go on. */
  void follow(std::size_t position, std::size_t k, long timeMs)
  {
    const Command& command = commands[position];
    const std::size_t steps = command.steps.size();
    const int size = static_cast<int>(history.size());
    for(int i = oldest; i < size; i++)
    {
      const int cell = command.steps[k].hold ? i + capacity() : i;
      if(cells[cell].step != static_cast<int>(k))
        continue;
      // A hold that is not long enough yet keeps the previous steps alive.
      const bool complete = completeAt(cell, timeMs);
      if(!complete && !history[i].active)
        continue;
      const std::size_t done = complete ? k + 1 : k;
      const long end = endAt(cell, timeMs);
      const double part = static_cast<double>(done) / static_cast<double>(steps);
      if(done < steps && part > progress && within(timeMs - end, gapMs)
         && within(end - originAfter(cell, timeMs), windowMs) && open(command, k, i))
      {
        progress = part;
        progressIndex = static_cast<int>(position);
      }
    }
  }

  /** Tests one command, and returns the oldest untested input that completes it. */
  Match evaluate(std::size_t position, long timeMs)
  {
    const Command& command = commands[position];
    if(!untested && !command.hasHold && !within(timeMs - lastInput, gapMs))
      return {};

    // Without a hold, older inputs cannot take part in a command that is
    // completed or still in progress.
    const int size = static_cast<int>(history.size());
    oldest = 0;
    if(!command.hasHold)
    {
      const long reference = untested ? std::min(firstUntested, timeMs) : timeMs;
      const double reach = static_cast<double>(windowMs) + static_cast<double>(gapMs);
      oldest = size;
      while(oldest > 0
            && static_cast<double>(reference - history[oldest - 1].start) <= reach)
        oldest--;
    }

    for(std::size_t k = 0; k < command.steps.size(); k++)
    {
      if(!extend(command, k))
        return {};
      follow(position, k, timeMs);
    }

    const bool hold = command.steps.back().hold;
    for(int i = oldest; i < size; i++)
    {
      const int cell = hold ? i + capacity() : i;
      const Occurrence& last = history[i];
      if(cells[cell].step < 0 || !completeAt(cell, timeMs)
         || !(hold ? last.active || last.ended : last.started))
        continue;
      const long end = endAt(cell, timeMs);
      const long duration = end - originAfter(cell, timeMs);
      if(within(duration, windowMs))
        return {cell, end, duration};
    }
    return {};
  }

  void consume(int cell)
  {
    for(std::size_t i = 0; i < history.size(); i++)
      if(marked(mask(cell), static_cast<int>(i)))
        history[i].used = true;
  }

  std::size_t maximumCommands;
  std::vector<Symbol> symbols;
  std::vector<Command> commands;

  boost::circular_buffer<Occurrence> history; ///< Oldest input first.
  int currentDirection = 0;
  bool untested = false;
  bool intervalRunning = false;
  long lastTime = std::numeric_limits<long>::min();
  long lastInput = 0;
  long firstUntested = 0;
  long lastTrigger = 0;

  // Working memory of evaluate(), two cells per input of the history from
  // `oldest` on, and one mask per cell. The last mask belongs to the step being
  // matched.
  int oldest = 0;
  std::vector<Cell> cells;
  std::size_t maskWords;
  std::vector<std::uint32_t> masks;
};
}
