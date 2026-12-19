// Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
// written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
// the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
// is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
// and the evaluator is code that reports the first step that went wrong.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int RIGHT = 0, WRONG = 1;  // the two ways to do a step
const int NO_LESSON = -1;

// The lessons kept between attempts, oldest first. A lesson says which way of doing one step to avoid.
// A new lesson about a step replaces the old one, and when there are more than `capacity` lessons (0
// for no limit) the oldest is dropped.
class Memory {
 public:
  explicit Memory(int capacity) : capacity_(capacity) {}

  int size() const { return static_cast<int>(steps_.size()); }

  // Which way the memory says to avoid at this step, or NO_LESSON.
  int lesson_for(int step) const {
    for (std::size_t k = 0; k < steps_.size(); k++) {
      if (steps_[k] == step) return avoid_[k];
    }
    return NO_LESSON;
  }

  // Add a lesson. Return the rows of the lessons that had to go to make room for it.
  std::vector<int> learn(int step, int avoid, int row) {
    std::vector<int> dropped;
    for (std::size_t k = 0; k < steps_.size(); k++) {
      if (steps_[k] == step) {
        dropped.push_back(rows_[k]);
        forget(k);
        break;
      }
    }
    steps_.push_back(step);
    avoid_.push_back(avoid);
    rows_.push_back(row);
    if (capacity_ > 0 && size() > capacity_) {
      dropped.push_back(rows_[0]);
      forget(0);
    }
    return dropped;
  }

 private:
  void forget(std::size_t k) {
    const std::ptrdiff_t at = static_cast<std::ptrdiff_t>(k);
    steps_.erase(steps_.begin() + at);
    avoid_.erase(avoid_.begin() + at);
    rows_.erase(rows_.begin() + at);
  }

  int capacity_;
  std::vector<int> steps_;  // the step each lesson is about
  std::vector<int> avoid_;  // the way it says to avoid
  std::vector<int> rows_;   // where each lesson is shown
};

// The stand-in for the agent: at every step it takes the wrong way with the step's chance, unless a
// lesson rules one of the two ways out, in which case it takes the other.
std::vector<int> scripted_attempt(const std::vector<int>& pulls, const Memory* memory, Prng& prng) {
  std::vector<int> choices;
  for (int step = 0; step < static_cast<int>(pulls.size()); step++) {
    const bool tempted = prng.next_int(100) < pulls[static_cast<std::size_t>(step)];
    const int lesson = memory == nullptr ? NO_LESSON : memory->lesson_for(step);
    if (lesson == WRONG) {
      choices.push_back(RIGHT);
    } else if (lesson == RIGHT) {
      choices.push_back(WRONG);
    } else {
      choices.push_back(tempted ? WRONG : RIGHT);
    }
  }
  return choices;
}

struct Verdict {
  int step;   // the step blamed, or -1 for a pass
  int avoid;  // the way to avoid there
};

// The evaluator: the first step done the wrong way, and the way to avoid there. With `error` percent
// chance it blames a step that was done right instead.
Verdict evaluate(const std::vector<int>& choices, int error, Prng& prng) {
  int first = -1;
  for (int step = 0; step < static_cast<int>(choices.size()); step++) {
    if (choices[static_cast<std::size_t>(step)] == WRONG) {
      first = step;
      break;
    }
  }
  if (first < 0) return {-1, RIGHT};
  if (error > 0 && prng.next_int(100) < error) {
    std::vector<int> innocent;
    for (int step = 0; step < static_cast<int>(choices.size()); step++) {
      if (choices[static_cast<std::size_t>(step)] == RIGHT) innocent.push_back(step);
    }
    if (!innocent.empty()) {
      const int pick = prng.next_int(static_cast<int>(innocent.size()));
      return {innocent[static_cast<std::size_t>(pick)], RIGHT};
    }
  }
  return {first, WRONG};
}

// One run of the loop, untraced. Return the attempt that passed, or 0 if none did.
int episode(const std::vector<int>& pulls, bool with_lessons, int capacity, int error, int max_attempts, Prng& prng) {
  Memory memory(capacity);
  for (int attempt = 1; attempt <= max_attempts; attempt++) {
    const std::vector<int> choices = scripted_attempt(pulls, with_lessons ? &memory : nullptr, prng);
    const Verdict v = evaluate(choices, error, prng);
    if (v.step < 0) return attempt;
    if (with_lessons) memory.learn(v.step, v.avoid, 0);
  }
  return 0;
}

std::string lesson_text(const std::vector<std::string>& names, const std::vector<std::string>& pitfalls, int step,
                        int avoid) {
  const std::size_t at = static_cast<std::size_t>(step);
  if (avoid == WRONG) return names[at] + ": avoid \"" + pitfalls[at] + "\"";
  return names[at] + ": do it another way";
}

// The same loop as `episode`, shown attempt by attempt.
int show_episode(const std::vector<std::string>& names, const std::vector<std::string>& pitfalls,
                 const std::vector<int>& pulls, bool with_lessons, int capacity, int error, int max_attempts,
                 Prng& prng, Tracer& t) {
  TracedGrid attempts = t.table("attempts", {}, names);
  std::optional<TracedGrid> lessons;
  if (with_lessons) lessons.emplace(t.table("lessons", {}, {"attempt"}));
  Memory memory(capacity);
  for (int attempt = 1; attempt <= max_attempts; attempt++) {
    t.set("attempt", attempt);
    const std::vector<int> choices = scripted_attempt(pulls, with_lessons ? &memory : nullptr, prng);
    const int row = attempts.add_row("attempt " + std::to_string(attempt));
    for (int step = 0; step < static_cast<int>(names.size()); step++) {
      const bool right = choices[static_cast<std::size_t>(step)] == RIGHT;
      attempts.set_text(row, step, right ? "ok" : "bad");
      attempts.mark(row, step, right ? "done" : "target");
    }
    const Verdict v = evaluate(choices, error, prng);
    if (v.step < 0) {
      t.note("Attempt " + std::to_string(attempt) + " passes: every step is done the right way");
      return attempt;
    }
    attempts.mark(row, v.step, "pivot");
    if (!lessons) continue;
    const int lesson_row = lessons->add_row(lesson_text(names, pitfalls, v.step, v.avoid));
    lessons->set(lesson_row, 0, attempt);
    if (v.avoid == RIGHT) {
      lessons->mark(lesson_row, 0, "path");
      t.note("The evaluator blames \"" + names[static_cast<std::size_t>(v.step)] +
             "\", which was done right. The lesson it leaves will push the next attempts into the pitfall there");
    }
    for (const int dropped : memory.learn(v.step, v.avoid, lesson_row)) lessons->mark(dropped, 0, "frontier");
    t.set("lessons in memory", memory.size());
  }
  t.note("None of the " + std::to_string(max_attempts) + " attempts passes");
  return 0;
}

struct Solved {
  int lessons;  // episodes the loop with lessons solved in the end
  int blind;
};

// Run many episodes both ways, each pair from the same random draws, and chart the share solved
// within 1, 2, ... attempts.
Solved compare(const std::vector<int>& pulls, int capacity, int error, int max_attempts, int episodes, Prng& prng,
               TracedPlot& chart) {
  // solved_lessons[k]: episodes that passed on attempt k
  std::vector<int> solved_lessons(static_cast<std::size_t>(max_attempts + 1), 0);
  std::vector<int> solved_blind(static_cast<std::size_t>(max_attempts + 1), 0);
  for (int e = 0; e < episodes; e++) {
    const int seed = prng.next_int(1000000000);
    Prng first(static_cast<std::uint64_t>(seed));
    solved_lessons[static_cast<std::size_t>(episode(pulls, true, capacity, error, max_attempts, first))]++;
    Prng second(static_cast<std::uint64_t>(seed));
    solved_blind[static_cast<std::size_t>(episode(pulls, false, capacity, error, max_attempts, second))]++;
  }
  int within_lessons = 0;
  int within_blind = 0;
  for (int k = 1; k <= max_attempts; k++) {
    within_lessons += solved_lessons[static_cast<std::size_t>(k)];
    within_blind += solved_blind[static_cast<std::size_t>(k)];
    chart.add("with lessons", k, 100.0 * within_lessons / episodes);
    chart.add("blind retries", k, 100.0 * within_blind / episodes);
  }
  return {within_lessons, within_blind};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Done right");
  t.legend("target", "Pitfall");
  t.legend("pivot", "Blamed by the evaluator");
  t.legend("path", "Wrong lesson");
  t.legend("frontier", "No longer in memory");
  std::vector<std::string> names;
  std::vector<std::string> pitfalls;
  std::vector<int> pulls;
  for (const Json& step : input["steps"].as_array()) {
    names.push_back(step["name"].as_string());
    pitfalls.push_back(step["pitfall"].as_string());
    pulls.push_back(static_cast<int>(step["pull"].as_int()));
  }
  const bool with_lessons = input["mode"].as_string() == "lessons";
  const int capacity = static_cast<int>(input["capacity"].as_int());
  const int error = static_cast<int>(input["evaluator_error"].as_int());
  const int max_attempts = static_cast<int>(input["max_attempts"].as_int());
  const int episodes = static_cast<int>(input["episodes"].as_int());
  Prng shown(static_cast<std::uint64_t>(input["seed"].as_int()));
  show_episode(names, pitfalls, pulls, with_lessons, capacity, error, max_attempts, shown, t);
  TracedPlot chart = t.plot("solved within this many attempts", {"with lessons", "blind retries"}, "attempts",
                            "percent of episodes");
  Prng many(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Solved solved = compare(pulls, capacity, error, max_attempts, episodes, many, chart);
  t.set("solved with lessons", std::to_string(solved.lessons) + " of " + std::to_string(episodes));
  t.set("solved by blind retries", std::to_string(solved.blind) + " of " + std::to_string(episodes));
  t.note("Over " + std::to_string(episodes) + " episodes of up to " + std::to_string(max_attempts) +
         " attempts, the loop with lessons solves " + std::to_string(solved.lessons) + " and blind retries solve " +
         std::to_string(solved.blind) + ". Each pair of episodes starts from the same random draws");
}

ALGOVIZ_TOPIC("agents/reflexion", run)

}  // namespace
