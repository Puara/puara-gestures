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
 * | `s&t` | `s` and `t` together, in any order, or `t` while the direction or the group state `s` is held | `A&B`, `6&A` |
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
 * An input that has one state among several (a touch zone, a hand shape) is a
 * group, see `group()`. An input can also carry a value, such as the pressure
 * of a finger, which `value()` returns when the command fires.
 *
 * A command fires on its last step. Commands are tried in the order of their
 * registration, and the inputs of a command that fired cannot take part in
 * another one. When two commands complete in the same loop with different
 * inputs, the second one fires on the next `update()`.
 *
 * `docs/combo.md` describes the notation, the timing rules and their limits.
 *
 * @note The constructor, `symbol()`, `group()` and `add()` allocate memory. The methods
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
   * direction or a group state that is still held when the last one arrives can
   * be older.
   */
  unsigned long simultaneousMs = 50;

  /**
   * @brief Accept other inputs between the steps of a command.
   *
   * When false, the steps have to follow each other in the input. The neutral
   * direction (5) and the neutral state of a group are always accepted between
   * two steps.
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
      , chains(2 * history.capacity())
      , setWords((history.capacity() + 31) / 32)
      , chainInputs(chains.size() * setWords)
      , stepInputs(setWords)
      , firedInputs(setWords)
      , values(history.capacity())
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
    symbols.push_back({name, kind, false, noGroup, false});
    return firstNamedId + static_cast<int>(symbols.size()) - 1;
  }

  /**
   * @brief Register an input that is in one state among several, such as the
   * zones of a touch strip. Call it at setup and keep the result.
   *
   * The states are symbols named after the group and numbered from 0. The group
   * "zone" with 3 states has the symbols `zone0`, `zone1` and `zone2`. Report the
   * current state with `set()`.
   *
   * The states follow the rules of the directions. In `zone1&A`, A can come at
   * any time while the zone 1 lasts.
   *
   * @param name Start of the names, which follows the rules of `symbol()`.
   * @param states Number of states.
   * @param neutral State that means "nothing", which never counts as noise when
   * `allowNoise` is false. -1 when there is none.
   * @return The id to give to `set()`, or -1 when `states` is below 1, or when
   * a name is not valid or already registered.
   */
  int group(const char* name, int states, int neutral = -1)
  {
    if(name == nullptr || nameEnd(name) == name || *nameEnd(name) != '\0' || states < 1)
      return -1;
    const auto stateName = [name](int i) { return name + std::to_string(i); };
    for(int i = 0; i < states; i++)
    {
      const std::string state = stateName(i);
      if(findSymbol(state.c_str(), state.c_str() + state.size()) >= 0)
        return -1;
    }
    const int id = firstNamedId + static_cast<int>(symbols.size());
    for(int i = 0; i < states; i++)
      symbols.push_back({stateName(i), State, false, id, i == neutral});
    return id;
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

  /** @brief Report the current state of a group, timed with the library clock. */
  void set(int group, int state) { set(group, state, now()); }

  /**
   * @brief Report the current state of a group. It can be called on every loop,
   * because only the changes count.
   * @param group Id returned by `group()`. Other values are ignored.
   * @param state State from 0, or -1 when the group is in none of them. Other
   * values are ignored.
   * @param timeMs Time of the input, in milliseconds.
   * @param value Value of the input, see `value()`.
   */
  void set(int group, int state, long timeMs, double value = 1.0)
  {
    advance(timeMs);
    if(!isNamed(group) || groupOf(group) != group)
      return;
    if(state == -1)
      releaseGroup(group, timeMs);
    else if(state >= 0 && groupOf(group + state) == group)
      press(group + state, timeMs, value);
  }

  /** @brief Report that a symbol is pressed, timed with the library clock. */
  void press(int id) { press(id, now()); }

  /**
   * @brief Report that a `State` symbol is pressed. It can be called on every
   * loop while the button is down, and only the first call counts.
   * @param id Id returned by `symbol()`. Other values are ignored.
   * @param timeMs Time of the input, in milliseconds.
   * @param value Value of the input, see `value()`.
   */
  void press(int id, long timeMs, double value = 1.0)
  {
    advance(timeMs);
    if(!isNamed(id) || symbols[id - firstNamedId].pressed)
      return;
    releaseGroup(groupOf(id), timeMs);
    symbols[id - firstNamedId].pressed = true;
    push(id, timeMs, true, value);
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
   * @param value Value of the input, see `value()`.
   */
  void event(int id, long timeMs, double value = 1.0)
  {
    advance(timeMs);
    if(isNamed(id))
      push(id, timeMs, false, value);
  }

  /** @brief Time of the library clock, for the calls that also give a value. */
  static long now()
  {
    return static_cast<long>(puara_gestures::utils::getCurrentTimeMilliseconds());
  }

  /**
   * @brief Value of one step of the last command that fired, such as the
   * pressure of a finger.
   *
   * It is the value given to `press()`, `event()` or `set()`, and 1 when none was
   * given. Directions always have 1. In `s&t`, it is the value of the last symbol
   * that arrived.
   *
   * @param step Position of the step in the command, starting at 0. In `236A`,
   * the step of A is 3.
   * @return The value, or 0 for a diagonal that the performer skipped, a step that
   * does not exist, and before the first trigger.
   */
  double value(std::size_t step) const
  {
    return step < values.size() ? values[step] : 0.0;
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
      const Completion completion = evaluate(position, timeMs);
      if(!completion.chain.exists())
      {
        position++;
        continue;
      }

      const ChainId chain = completion.chain;
      std::copy_n(inputsOf(chain), setWords, firedInputs.begin());
      const bool ignored = tooSoon(completion.time);
      if(!ignored)
        keepValues(commands[position], chain);
      useFiredInputs();
      if(ignored)
      {
        // The inputs of an ignored command are used up, so the progress of
        // the commands already evaluated may have changed.
        progress = 0.0;
        progressIndex = -1;
        position = 0;
        continue;
      }

      fire(position, completion);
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
    std::fill(values.begin(), values.end(), 0.0);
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
  static constexpr int neutralDirection = 5;
  static constexpr int firstNamedId = 10;
  static constexpr int noGroup = 0;
  static constexpr std::size_t symbolsPerStep = 4;
  static constexpr std::array<int, symbolsPerStep> nothingHeld{-1, -1, -1, -1};

  struct Symbol
  {
    std::string name;
    Kind kind;
    bool pressed;
    int group;    ///< Id of the first symbol of its group, or `noGroup`.
    bool neutral; ///< Never counts as noise.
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
    double value; ///< See `value()`.
  };

  /** The inputs that play one step. `stepInputs` holds their positions. */
  struct StepMatch
  {
    int first = -1; ///< Oldest input, -1 when the step does not match.
    long start = 0; ///< Time of the step, or start of the hold.
    /** Directions and group states already held before `s&t`, -1 for none. */
    std::array<int, symbolsPerStep> held = nothingHeld;

    bool holds(int input) const
    {
      return std::find(held.begin(), held.end(), input) != held.end();
    }
  };

  /**
   * The shortest way to play the first steps of a command with a given last
   * input (see "Matching" below).
   */
  struct Chain
  {
    int step = -1;   ///< Position of its last step, -1 when there is no chain.
    long start = 0;  ///< Time of the last step, or start of its hold.
    long origin = 0; ///< Time of the first step, moved forward by the length of
                     ///< each hold. The time since `origin` is the duration.
  };

  /** Names a chain by its last input, and by the kind of its last step. */
  struct ChainId
  {
    int input = -1;
    bool hold = false;

    bool exists() const { return input >= 0; }
  };

  /** A command that is complete. */
  struct Completion
  {
    ChainId chain;
    long time = 0;
    long duration = 0;
  };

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

  /**
   * Group of a symbol, which is the id of its first symbol. The directions are
   * the group 1.
   */
  int groupOf(int id) const
  {
    if(isDirection(id))
      return 1;
    return isNamed(id) ? symbols[id - firstNamedId].group : noGroup;
  }

  /** Releases the current state of a group. */
  void releaseGroup(int group, long timeMs)
  {
    if(group == noGroup)
      return;
    for(int id = group; groupOf(id) == group; id++)
      release(id, timeMs);
  }

  bool isNeutral(int id) const
  {
    return isNamed(id) ? symbols[id - firstNamedId].neutral : id == neutralDirection;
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

  void push(int id, long timeMs, bool active, double value = 1.0)
  {
    if(history.full())
    {
      // Drops the input that ended first, and keeps the states still held.
      auto endedFirst = history.end();
      for(auto i = history.begin(); i != history.end(); ++i)
        if(!i->active && (endedFirst == history.end() || i->end < endedFirst->end))
          endedFirst = i;
      if(endedFirst != history.end())
        history.rerase(endedFirst);
    }
    history.push_back({id, timeMs, timeMs, active, false, true, false, value});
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

  void fire(std::size_t position, const Completion& completion)
  {
    trigger = true;
    index = static_cast<int>(position);
    count++;
    durationMs = static_cast<unsigned long>(completion.duration);
    speed = durationMs == 0
                ? 1.0
                : 1.0 - static_cast<double>(durationMs) / static_cast<double>(windowMs);
    progress = 1.0;
    progressIndex = index;
    lastTrigger = completion.time;
    intervalRunning = true;
  }

  bool tooSoon(long timeMs) const
  {
    return intervalRunning && minInterval > 0
           && (timeMs < lastTrigger
               || static_cast<unsigned long>(timeMs - lastTrigger) < minInterval);
  }

  // Matching
  //
  // `history` holds the inputs in the order in which they started. A chain is
  // one way to play the first steps of a command: each step takes one input
  // (or several, for `s&t` and for a charge that moves between diagonals) and
  // comes at most `gapMs` after the step before.
  //
  // evaluate() plays a command one step at a time over the whole history, and
  // keeps the best chain that ends at each input. For 236A and the inputs
  // 2 3 6 5 A, the chains are:
  //
  //   input          2     3     6     5     A
  //   after step 2   2     .     .     .     .
  //   after step 3   2     23    .     .     .
  //   after step 6   .     .     236   .     .
  //   after step A   .     .     .     .     236A
  //
  // The chain "2" is still there after step 3 because a motion may skip a
  // diagonal. Among the chains that end at the same input, the best one is the
  // shortest, which is the one with the newest `origin`. Every later step adds
  // the same time to all of them.
  //
  // An input has two chains, because it can hold a step and also play the next
  // one. In [4]4 with a single input, the first chain is a hold.
  //
  // Two members carry data between these functions, so that nothing is allocated
  // in the loop: evaluate() sets `oldest`, the first input worth looking at, and
  // match() fills `stepInputs`, to which chainEndingAt() adds the inputs of the
  // chain it extends.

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

  // A set of inputs is an array of `setWords` words, with one bit for each
  // position in the history.

  static void insert(std::uint32_t* set, int i) { set[i / 32] |= 1u << (i % 32); }

  static bool contains(const std::uint32_t* set, int i)
  {
    return (set[i / 32] & (1u << (i % 32))) != 0;
  }

  std::size_t slot(ChainId id) const
  {
    return static_cast<std::size_t>(id.input) + (id.hold ? history.capacity() : 0);
  }

  Chain& chainAt(ChainId id) { return chains[slot(id)]; }
  const Chain& chainAt(ChainId id) const { return chains[slot(id)]; }

  /** All the inputs that a chain uses. */
  std::uint32_t* inputsOf(ChainId id) { return &chainInputs[slot(id) * setWords]; }

  int newestInput() const { return static_cast<int>(history.size()) - 1; }

  /**
   * Input that holds the symbol `id` when the input `last` starts, or -1. Only
   * the directions and the groups can be held from before.
   */
  int findHeld(int id, int last) const
  {
    const int group = groupOf(id);
    if(group == noGroup || group == groupOf(history[last].symbol))
      return -1;
    int i = last - 1;
    while(i >= 0 && groupOf(history[i].symbol) != group)
      i--;
    const bool held = i >= 0 && history[i].symbol == id
                      && (history[i].active || history[i].end >= history[last].start);
    return held ? i : -1;
  }

  /** Matches one step with `last` as its newest input, and fills `stepInputs`. */
  StepMatch match(const Step& step, int last)
  {
    if(history[last].used)
      return {};
    std::fill(stepInputs.begin(), stepInputs.end(), 0u);
    return step.hold ? matchHold(step.symbols[0], last) : matchTogether(step, last);
  }

  /** Matches `[target]`. */
  StepMatch matchHold(int target, int last)
  {
    if(!charges(history[last].symbol, target))
      return {};
    insert(stepInputs.data(), last);
    int first = last;

    // The charge of a direction goes on while the stick moves between the
    // directions that contain it.
    for(int i = last - 1; i >= 0 && isDirection(target); i--)
    {
      const Occurrence& input = history[i];
      if(!isDirection(input.symbol) && allowNoise)
        continue;
      if(!isDirection(input.symbol) || !charges(input.symbol, target))
        break;
      if(input.used)
        return {};
      insert(stepInputs.data(), i);
      first = i;
    }
    return {first, history[first].start, nothingHeld};
  }

  /** Matches one symbol, or the symbols of `s&t` in any order. */
  StepMatch matchTogether(const Step& step, int last)
  {
    const long time = history[last].start;
    if(positionIn(step, history[last].symbol) < 0)
      return {};
    StepMatch result{last, time, nothingHeld};
    std::array<bool, symbolsPerStep> seen{};
    std::size_t found = 0;

    // A state held from before is a condition. The command uses it only when it
    // was played together with the other symbols.
    for(std::size_t position = 0; position < step.size; position++)
    {
      const int held = findHeld(step.symbols[position], last);
      if(held < 0)
        continue;
      result.held[position] = held;
      seen[position] = true;
      found++;
      if(within(time - history[held].start, simultaneousMs))
        insert(stepInputs.data(), held);
    }

    for(int i = last; i >= 0 && within(time - history[i].start, simultaneousMs); i--)
    {
      if(result.holds(i))
        continue;
      const int position = positionIn(step, history[i].symbol);
      if(position >= 0 && !seen[position] && !history[i].used)
      {
        seen[position] = true;
        insert(stepInputs.data(), i);
        if(++found == step.size)
        {
          result.first = i;
          return result;
        }
      }
      else if(!allowNoise && !isNeutral(history[i].symbol))
        break;
    }
    return {};
  }

  /** End of the last step of a chain, or `timeMs` for a hold that goes past it. */
  long endAt(ChainId id, long timeMs) const
  {
    if(!id.hold)
      return std::min(chainAt(id).start, timeMs);
    const Occurrence& input = history[id.input];
    return input.active ? timeMs : std::min(input.end, timeMs);
  }

  /** True when the last step of a chain is complete at the time `timeMs`. */
  bool completeAt(ChainId id, long timeMs) const
  {
    const long start = chainAt(id).start;
    return !id.hold
           || (timeMs >= start
               && static_cast<unsigned long>(endAt(id, timeMs) - start) >= chargeMs);
  }

  /** `origin` of a chain, moved forward by the hold of its last step. */
  long originAfter(ChainId id, long timeMs) const
  {
    const Chain& chain = chainAt(id);
    return id.hold ? chain.origin + (endAt(id, timeMs) - chain.start) : chain.origin;
  }

  /**
   * True when no other input separates the input `from` from the step in
   * `stepInputs`, whose newest input is `last`.
   */
  bool adjacent(int from, int last, const StepMatch& step) const
  {
    if(allowNoise)
      return true;
    for(int i = from + 1; i < last; i++)
      if(!step.holds(i) && !isNeutral(history[i].symbol)
         && !contains(stepInputs.data(), i))
        return false;
    return true;
  }

  /**
   * Newest chains that can come before the current step, one of each kind.
   * extend() goes from the newest input to the oldest, so they only move back.
   */
  struct Candidates
  {
    int plain;
    int hold;
  };

  /** Shortest chain that can come before a step whose newest input is `last`. */
  ChainId previousChain(
      const Command& command, const StepMatch& step, int last,
      Candidates& candidates) const
  {
    // A state held before the step cannot also be the previous step, so 66+A
    // needs two presses of 6.
    const auto usable = [&](ChainId id) {
      const int played = chainAt(id).step;
      return played >= 0
             && (!step.holds(id.input) || command.steps[played].size > 1)
             && completeAt(id, step.start);
    };

    ChainId best;
    for(const bool hold : {false, true})
    {
      int& newest = hold ? candidates.hold : candidates.plain;
      newest = std::min(newest, step.first - 1);
      while(newest >= oldest && !usable({newest, hold}))
        newest--;

      const ChainId id{newest, hold};
      if(newest >= oldest && within(step.start - endAt(id, step.start), gapMs)
         && adjacent(newest, last, step)
         && (!best.exists()
             || originAfter(id, step.start) > originAfter(best, step.start)))
        best = id;
    }
    return best;
  }

  /**
   * Best chain of the steps up to k whose newest input is `last`. Its inputs
   * are in `stepInputs`.
   */
  Chain
  chainEndingAt(const Command& command, std::size_t k, int last, Candidates& candidates)
  {
    const StepMatch step = match(command.steps[k], last);
    if(step.first < 0)
      return {};
    if(k == 0)
      return {0, step.start, step.start};

    const ChainId previous = previousChain(command, step, last, candidates);
    if(!previous.exists())
      return {};
    const std::uint32_t* previousInputs = inputsOf(previous);
    for(std::size_t word = 0; word < setWords; word++)
      stepInputs[word] |= previousInputs[word];
    return {static_cast<int>(k), step.start, originAfter(previous, step.start)};
  }

  /**
   * Replaces the chains of the first k steps by those of the first k + 1. The
   * loop goes from the newest input to the oldest, so the chains of the inputs
   * before `last` still end at the previous step. Returns false when no chain
   * is left.
   */
  bool extend(const Command& command, std::size_t k)
  {
    const bool hold = command.steps[k].hold;
    const bool skippable = optional(command, k);
    Candidates candidates{newestInput(), newestInput()};
    bool any = false;

    for(int last = newestInput(); last >= oldest; last--)
    {
      const Chain extended = chainEndingAt(command, k, last, candidates);
      Chain& chain = chainAt({last, hold});
      Chain& other = chainAt({last, !hold});

      // The chains that skip this step stay, unless the same input also gives
      // a chain that plays it and is not longer.
      if(!skippable)
        chain.step = other.step = -1;
      if(extended.step >= 0 && (chain.step < 0 || extended.origin >= chain.origin))
      {
        chain = extended;
        std::copy(stepInputs.begin(), stepInputs.end(), inputsOf({last, hold}));
      }
      any = any || chain.step >= 0 || other.step >= 0;
    }
    return any;
  }

  /**
   * True when the next step of the command can still follow the step k, whose
   * newest input is `from`. An input that already belongs to a next `s&t` does
   * not count as noise.
   */
  bool canGoOn(const Command& command, std::size_t k, int from) const
  {
    if(allowNoise)
      return true;
    std::size_t next = k + 1;
    while(next < command.steps.size() && optional(command, next))
      next++;
    const bool together = next < command.steps.size() && command.steps[next].size > 1;
    for(int i = from + 1; i <= newestInput(); i++)
      if(!isNeutral(history[i].symbol)
         && !(together && positionIn(command.steps[next], history[i].symbol) >= 0))
        return false;
    return true;
  }

  /** Updates `progress` with the chains that end at the step k and can go on. */
  void updateProgress(std::size_t position, std::size_t k, long timeMs)
  {
    const Command& command = commands[position];
    const std::size_t steps = command.steps.size();
    for(int i = oldest; i <= newestInput(); i++)
    {
      const ChainId id{i, command.steps[k].hold};
      if(chainAt(id).step != static_cast<int>(k))
        continue;
      // A hold that is not long enough yet keeps the previous steps alive.
      const bool complete = completeAt(id, timeMs);
      if(!complete && !history[i].active)
        continue;
      const std::size_t done = complete ? k + 1 : k;
      const long end = endAt(id, timeMs);
      const double part = static_cast<double>(done) / static_cast<double>(steps);
      if(done < steps && part > progress && within(timeMs - end, gapMs)
         && within(end - originAfter(id, timeMs), windowMs) && canGoOn(command, k, i))
      {
        progress = part;
        progressIndex = static_cast<int>(position);
      }
    }
  }

  /** First input that can take part in a command that is completed or in progress. */
  int firstUsefulInput(const Command& command, long timeMs) const
  {
    // A hold can be as old as the history.
    if(command.hasHold)
      return 0;
    const long reference = untested ? std::min(firstUntested, timeMs) : timeMs;
    const double reach = static_cast<double>(windowMs) + static_cast<double>(gapMs);
    int first = newestInput() + 1;
    while(first > 0 && static_cast<double>(reference - history[first - 1].start) <= reach)
      first--;
    return first;
  }

  /** Tests one command, and returns the oldest untested input that completes it. */
  Completion evaluate(std::size_t position, long timeMs)
  {
    const Command& command = commands[position];
    if(!untested && !command.hasHold && !within(timeMs - lastInput, gapMs))
      return {};

    oldest = firstUsefulInput(command, timeMs);
    for(std::size_t k = 0; k < command.steps.size(); k++)
    {
      if(!extend(command, k))
        return {};
      updateProgress(position, k, timeMs);
    }

    const bool hold = command.steps.back().hold;
    for(int i = oldest; i <= newestInput(); i++)
    {
      // A hold completes while it lasts or when it ends, and any other step
      // when it starts.
      const Occurrence& last = history[i];
      const bool justPlayed = hold ? last.active || last.ended : last.started;
      const ChainId id{i, hold};
      if(!justPlayed || chainAt(id).step < 0 || !completeAt(id, timeMs))
        continue;
      const long end = endAt(id, timeMs);
      const long duration = end - originAfter(id, timeMs);
      if(within(duration, windowMs))
        return {id, end, duration};
    }
    return {};
  }

  void useFiredInputs()
  {
    for(int i = 0; i <= newestInput(); i++)
      if(contains(firedInputs.data(), i))
        history[i].used = true;
  }

  /**
   * Fills `values` for a command that evaluate() has just completed.
   *
   * A chain does not remember its previous one, because extend() replaces it.
   * This function goes back from the last step, and plays the first steps again
   * to find the chain that came before each step.
   */
  void keepValues(const Command& command, ChainId chain)
  {
    std::fill(values.begin(), values.end(), 0.0);
    int step = chainAt(chain).step;
    values[step] = history[chain.input].value;
    while(step > 0)
    {
      for(int k = 0; k < step; k++)
        extend(command, k);
      Candidates candidates{newestInput(), newestInput()};
      chain = previousChain(
          command, match(command.steps[step], chain.input), chain.input, candidates);
      step = chainAt(chain).step; // smaller by more than 1 after a skipped diagonal
      values[step] = history[chain.input].value;
    }
  }

  std::size_t maximumCommands;
  std::vector<Symbol> symbols;
  std::vector<Command> commands;

  boost::circular_buffer<Occurrence> history; ///< Oldest input first.
  int currentDirection = 0;
  long lastInput = 0; ///< Time of the last start or end of an input.
  long lastTime = std::numeric_limits<long>::min();

  bool untested = false;  ///< An input started or ended since the last update without a trigger.
  long firstUntested = 0; ///< Time of the first of these inputs.

  long lastTrigger = 0;
  bool intervalRunning = false; ///< `minInterval` counts from `lastTrigger`.

  // Working memory of evaluate(), allocated once.
  int oldest = 0;                         ///< First input that evaluate() looks at.
  std::vector<Chain> chains;              ///< Two for each input, see slot().
  std::size_t setWords;                   ///< Length of a set of inputs.
  std::vector<std::uint32_t> chainInputs; ///< One set for each chain.
  std::vector<std::uint32_t> stepInputs;  ///< Inputs of the step being matched.
  std::vector<std::uint32_t> firedInputs; ///< Inputs of the command that fires.

  std::vector<double> values; ///< One for each step of the last command that fired.
};
}
