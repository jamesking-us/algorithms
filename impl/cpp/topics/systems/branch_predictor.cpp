// Branch predictors: guess whether each conditional branch will be taken before it is known, and count
// the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
// the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
// its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kSlots = 4;  // entries in a table: a branch at address pc uses entry pc mod 4, and two history bits make 4 patterns
enum Row { kAlways, kOneBit, kTwoBit, kHistory };  // rows of the predictors table
const std::vector<std::string> kNames = {"always taken", "one-bit", "two-bit", "history"};
constexpr int kMisses = kSlots;  // the column of wrong guesses

// The branches a small program executes, as (address, taken) pairs. Each round every branch runs once, in order.
// A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever; a branch with a percentage
// is taken at random that often.
std::vector<std::pair<int, bool>> branch_trace(const Json& branches, int rounds, Prng& prng) {
  std::vector<std::pair<int, bool>> trace;
  for (int r = 0; r < rounds; r++) {
    for (const Json& branch : branches.as_array()) {
      bool taken;
      if (branch.contains("pattern")) {
        const std::string& pattern = branch["pattern"].as_string();
        taken = pattern[static_cast<std::size_t>(r) % pattern.size()] == 'T';
      } else {
        const int roll = prng.next_int(100);
        taken = roll < branch["percent"].as_int();
      }
      trace.emplace_back(static_cast<int>(branch["pc"].as_int()), taken);
    }
  }
  return trace;
}

// A two-bit saturating counter after one more outcome: up for taken, down for not, staying within 0 to 3.
int counted(int counter, bool taken) {
  if (taken) return counter < 3 ? counter + 1 : 3;
  return counter > 0 ? counter - 1 : 0;
}

class Predictors {
 public:
  explicit Predictors(TracedGrid& table) : table_(&table) {
    for (int slot = 0; slot < kSlots; slot++) {
      table.set(kOneBit, slot, 0);  // "not taken last time"
      table.set(kTwoBit, slot, 1);  // weakly not taken
      table.set(kHistory, slot, 1);
    }
    for (int row = 0; row < 4; row++) {
      table.set(row, kMisses, 0);
    }
  }

  // Every predictor guesses the branch at `pc`, then learns the outcome. Returns the four guesses.
  std::array<bool, 4> branch(int pc, bool taken) {
    TracedGrid& table = *table_;
    const int slot = pc % kSlots;
    const int last = table.get(kOneBit, slot);
    const int counter = table.get(kTwoBit, slot);
    const int by_history = table.get(kHistory, history_);
    const std::array<bool, 4> guesses = {true, last == 1, counter >= 2, by_history >= 2};
    for (int row = 0; row < 4; row++) {
      if (guesses[static_cast<std::size_t>(row)] != taken) {
        misses_[static_cast<std::size_t>(row)]++;
        table.set(row, kMisses, misses_[static_cast<std::size_t>(row)]);
      }
    }
    if ((last == 1) != taken) {
      table.set(kOneBit, slot, taken ? 1 : 0);
    }
    if (counted(counter, taken) != counter) {
      table.set(kTwoBit, slot, counted(counter, taken));
    }
    if (counted(by_history, taken) != by_history) {
      table.set(kHistory, history_, counted(by_history, taken));
    }
    history_ = (history_ * 2 + (taken ? 1 : 0)) % kSlots;
    return guesses;
  }

  int misses(int row) const { return misses_[static_cast<std::size_t>(row)]; }

 private:
  TracedGrid* table_;
  int history_ = 0;  // the last two outcomes as a number: older outcome in the high bit, taken = 1
  std::array<int, 4> misses_ = {0, 0, 0, 0};
};

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const std::vector<std::pair<int, bool>> trace =
      branch_trace(input["branches"], static_cast<int>(input["rounds"].as_int()), prng);
  std::string letters;
  for (const auto& step : trace) letters += step.second ? 'T' : 'N';
  TracedText outcomes = t.text("outcomes", letters);
  TracedGrid table = t.table("predictors", kNames, {"0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"});
  TracedPlot chart = t.plot("accuracy", kNames, "branches seen", "percent right");
  Predictors predictors(table);
  int shown = -1;
  const int count = static_cast<int>(trace.size());
  for (int i = 0; i < count; i++) {
    const int pc = trace[static_cast<std::size_t>(i)].first;
    const bool taken = trace[static_cast<std::size_t>(i)].second;
    outcomes.pointer("now", i);
    if (pc != shown) {
      shown = pc;
      t.set("branch", "address " + std::to_string(pc) + ", entry " + std::to_string(pc % kSlots));
    }
    predictors.branch(pc, taken);
    for (int row = 0; row < 4; row++) {
      chart.add(kNames[static_cast<std::size_t>(row)], i + 1, 100.0 * (i + 1 - predictors.misses(row)) / (i + 1));
    }
  }
  outcomes.pointer("now", -1);
  std::string wrong;
  for (int row = 0; row < 4; row++) {
    if (row > 0) wrong += ", ";
    wrong += kNames[static_cast<std::size_t>(row)] + " " + std::to_string(predictors.misses(row));
  }
  t.note("Wrong guesses out of " + std::to_string(count) + ": " + wrong);
}

ALGOVIZ_TOPIC("systems/branch-predictor", run)

}  // namespace
