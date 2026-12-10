// Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
// raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
// while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
// The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
// then a seeded random choice.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kTurn = 2;  // rows 0 and 1 of the shared table are the flags
// The steps of each thread's loop.
enum Step { kRaise, kGiveTurn, kCheckFlag, kCheckTurn, kCritical, kLower };
const char* const kLines[] = {"flag[me] = 1",     "turn = other",     "while flag[other]",
                              "and turn == other", "critical section", "flag[me] = 0"};
constexpr int kMaxSteps = 200;  // the scheduler stops here even if a thread has not finished

// Peterson's order, and two broken variants: the turn given before the flag is raised, and no turn at all.
std::vector<Step> program_of(const std::string& variant) {
  if (variant == "turn-first") return {kGiveTurn, kRaise, kCheckFlag, kCheckTurn, kCritical, kLower};
  if (variant == "flags-only") return {kRaise, kCheckFlag, kCritical, kLower};
  return {kRaise, kGiveTurn, kCheckFlag, kCheckTurn, kCritical, kLower};
}

std::vector<std::string> line_labels(const std::vector<Step>& program) {
  std::vector<std::string> labels;
  for (Step step : program) labels.emplace_back(kLines[step]);
  return labels;
}

class Peterson {
 public:
  Peterson(const std::string& variant, int rounds, Tracer& t)
      : program_(program_of(variant)),
        rounds_(rounds),
        t_(&t),
        shared_(t.table("shared", {"flag[0]", "flag[1]", "turn"}, {"value"})),
        code_(t.table("program", {"T0", "T1"}, line_labels(program_))),
        chart_(t.plot("critical section", {"threads inside"}, "step", "threads")) {
    for (int row = 0; row < 3; row++) shared_.set(row, 0, 0);
    for (int i = 0; i < 2; i++) code_.mark(i, 0, "active");
    chart_.add("threads inside", 0, 0);
  }

  // Run the threads until both have finished their rounds. Return the most that were ever
  // inside the critical section at once.
  int simulate(const std::string& schedule, std::uint64_t seed) {
    Prng prng(seed);
    int running = -1;
    for (int now = 1; now <= kMaxSteps; now++) {
      if (done_[0] == rounds_ && done_[1] == rounds_) break;
      if (stuck()) {
        t_->note("Both flags are up and each thread waits for the other's to fall: they wait for ever");
        break;
      }
      int i = now <= static_cast<int>(schedule.size()) ? schedule[static_cast<std::size_t>(now - 1)] - '0'
                                                        : prng.next_int(2);
      if (done_[i] == rounds_) i = 1 - i;  // a finished thread has nothing left to run
      if (i != running) {
        running = i;
        t_->set("running", "T" + std::to_string(i));
      }
      step(i, now);
    }
    t_->set("most inside at once", most_);
    return most_;
  }

 private:
  Step at(int i) const { return program_[static_cast<std::size_t>(pc_[i])]; }

  bool has(Step step) const { return std::find(program_.begin(), program_.end(), step) != program_.end(); }

  // Move thread i's program counter to `step`, and show where it is.
  void go(int i, Step step) {
    code_.mark(i, pc_[i], "idle");
    pc_[i] = static_cast<int>(std::find(program_.begin(), program_.end(), step) - program_.begin());
    code_.mark(i, pc_[i], step == kCritical ? "path" : "active");
  }

  Step next(int i) const { return program_[static_cast<std::size_t>(pc_[i] + 1)]; }

  // Is every unfinished thread spinning on a flag that can no longer change?
  bool stuck() const {
    for (int i = 0; i < 2; i++) {
      if (done_[i] < rounds_) {
        if (at(i) != kCheckFlag || has(kCheckTurn) || shared_.value(1 - i, 0) == 0) return false;
      }
    }
    return true;
  }

  // Thread i carries out its next step, which reads or writes one shared variable.
  void step(int i, int now) {
    const int other = 1 - i;
    switch (at(i)) {
      case kRaise:
        shared_.set(i, 0, 1);
        go(i, next(i));
        break;
      case kGiveTurn:
        shared_.set(kTurn, 0, other);
        go(i, next(i));
        break;
      case kCheckFlag:
        if (shared_.get(other, 0) == 0) {
          enter(i, now);  // the other thread does not want in
        } else if (has(kCheckTurn)) {
          go(i, kCheckTurn);
        }
        // otherwise spin on the flag
        break;
      case kCheckTurn:
        if (shared_.get(kTurn, 0) == other) {
          go(i, kCheckFlag);  // the other thread has the turn: keep waiting
        } else {
          enter(i, now);
        }
        break;
      case kCritical:  // leave the critical section
        chart_.add("threads inside", now, inside_);
        inside_--;
        chart_.add("threads inside", now, inside_);
        go(i, kLower);
        break;
      case kLower:
        shared_.set(i, 0, 0);
        done_[i]++;
        if (done_[i] == rounds_) {
          code_.mark(i, pc_[i], "done");
        } else {
          go(i, program_[0]);
        }
        break;
    }
  }

  void enter(int i, int now) {
    go(i, kCritical);
    chart_.add("threads inside", now, inside_);
    inside_++;
    chart_.add("threads inside", now, inside_);
    most_ = std::max(most_, inside_);
    if (inside_ > 1) t_->note("Both threads are in the critical section: mutual exclusion is broken");
  }

  std::vector<Step> program_;
  int rounds_;
  Tracer* t_;
  TracedGrid shared_;
  TracedGrid code_;
  TracedPlot chart_;
  int pc_[2] = {0, 0};    // the position in the program of each thread's next step
  int done_[2] = {0, 0};  // rounds finished
  int inside_ = 0;
  int most_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "Next step");
  t.legend("path", "In critical section");
  t.legend("done", "Finished");
  Peterson peterson(input["variant"].as_string(), static_cast<int>(input["rounds"].as_int()), t);
  peterson.simulate(input["schedule"].as_string(), static_cast<std::uint64_t>(input["seed"].as_int()));
}

ALGOVIZ_TOPIC("systems/peterson-algorithm", run)

}  // namespace
