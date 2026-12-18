// Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
// counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
// after a cool-down it goes half-open and lets a single probe through, which closes it on success and
// opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
// failed call costs a fixed timeout.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum class State { Closed, Open, HalfOpen };
const int TOOL = 0, BREAKER = 1, CALL = 2, FAILURES = 3;  // the rows of the timeline

std::string name_of(State state) {
  return state == State::Closed ? "closed" : state == State::Open ? "open" : "half-open";
}

// A stand-in for calling a remote tool: it fails in every step the script marks as down, and otherwise
// in `flake` percent of calls.
bool flaky_tool(const std::vector<int>& health, int step, int flake, Prng& prng) {
  if (health[static_cast<std::size_t>(step)] == 0) return false;
  if (flake > 0 && prng.next_int(100) < flake) return false;
  return true;
}

class Breaker {
 public:
  // `threshold` failures in a row open the breaker; an open breaker waits `cooldown` steps before it
  // lets a probe through.
  Breaker(Tracer& t, int threshold, int cooldown) : t_(t), threshold_(threshold), cooldown_(cooldown) {
    t_.set("breaker", name_of(State::Closed));
  }

  State state() const { return state_; }
  int failures() const { return failures_; }  // in a row

  // May a call go to the tool now? An open breaker turns half-open once the cool-down is over.
  bool allows(int now) {
    if (state_ == State::Open && now - opened_at_ > cooldown_) move(State::HalfOpen);
    return state_ != State::Open;
  }

  // Take note of how a call that reached the tool ended.
  void record(bool succeeded, int now) {
    if (succeeded) {
      failures_ = 0;
      if (state_ == State::HalfOpen) move(State::Closed);
      return;
    }
    failures_++;
    if (state_ == State::HalfOpen || failures_ >= threshold_) {
      opened_at_ = now;
      move(State::Open);
    }
  }

 private:
  void move(State state) {
    state_ = state;
    t_.set("breaker", name_of(state));
  }

  Tracer& t_;
  int threshold_;
  int cooldown_;
  State state_ = State::Closed;
  int failures_ = 0;
  int opened_at_ = 0;
};

struct Calls {
  std::vector<std::string> outcomes;  // "ok", "fail", or "fast" for a call the breaker turned away
  int reached;                        // calls that reached the tool
  int failed;                         // how many of those failed
  int waited;                         // time spent waiting for failures
};

// Make one call in every step, through the breaker if there is one.
Calls call_tool(TracedGrid& timeline, Tracer& t, Breaker* breaker, const std::vector<int>& health, int flake,
                int timeout, Prng& prng) {
  Calls calls{{}, 0, 0, 0};
  int failures = 0;  // in a row, for the run without a breaker
  for (int step = 0; step < static_cast<int>(health.size()); step++) {
    if (breaker != nullptr) {
      const bool allowed = breaker->allows(step);
      const State state = breaker->state();
      timeline.set_text(BREAKER, step, state == State::Closed ? "C" : state == State::Open ? "O" : "H");
      if (state != State::Closed) timeline.mark(BREAKER, step, state == State::Open ? "frontier" : "active");
      if (!allowed) {
        calls.outcomes.push_back("fast");
        timeline.set_text(CALL, step, "fast");
        timeline.mark(CALL, step, "visited");
        continue;
      }
    }
    const bool succeeded = flaky_tool(health, step, flake, prng);
    calls.reached++;
    t.set("calls that reached the tool", calls.reached);
    if (succeeded) {
      failures = 0;
      calls.outcomes.push_back("ok");
      timeline.set_text(CALL, step, "ok");
      timeline.mark(CALL, step, "done");
    } else {
      failures++;
      calls.failed++;
      calls.waited += timeout;
      calls.outcomes.push_back("fail");
      timeline.set_text(CALL, step, "fail");
      timeline.mark(CALL, step, "rejected");
      t.set("time spent waiting", calls.waited);
    }
    if (breaker != nullptr) {
      breaker->record(succeeded, step);
      failures = breaker->failures();
    }
    timeline.set(FAILURES, step, failures);
  }
  return calls;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Tool is down");
  t.legend("frontier", "Breaker open");
  t.legend("active", "Half-open: one probe");
  t.legend("done", "Served");
  t.legend("rejected", "Failed after a timeout");
  t.legend("visited", "Turned away at once");
  const std::vector<int> health = input["health"].as_int_vector();
  const int steps = static_cast<int>(health.size());
  const int threshold = static_cast<int>(input["threshold"].as_int());
  const int timeout = static_cast<int>(input["timeout"].as_int());
  std::vector<std::string> columns;
  for (int step = 0; step < steps; step++) columns.push_back(std::to_string(step));
  TracedGrid timeline = t.table("calls", {"tool up", "breaker", "call", "failures in a row"}, columns);
  for (int step = 0; step < steps; step++) {
    timeline.set(TOOL, step, health[static_cast<std::size_t>(step)]);
    if (health[static_cast<std::size_t>(step)] == 0) timeline.mark(TOOL, step, "target");
  }
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  if (threshold == 0) {
    t.set("calls that reached the tool", 0);
    t.set("time spent waiting", 0);
    const Calls calls = call_tool(timeline, t, nullptr, health, static_cast<int>(input["flake"].as_int()), timeout, prng);
    t.note("With no breaker all " + std::to_string(steps) + " calls reached the tool: " + std::to_string(calls.failed) +
           " failed, each after a timeout of " + std::to_string(timeout) + ", " + std::to_string(calls.waited) +
           " in all");
    return;
  }
  Breaker breaker(t, threshold, static_cast<int>(input["cooldown"].as_int()));
  t.set("calls that reached the tool", 0);
  t.set("time spent waiting", 0);
  const Calls calls = call_tool(timeline, t, &breaker, health, static_cast<int>(input["flake"].as_int()), timeout, prng);
  t.note("The breaker turned away " + std::to_string(steps - calls.reached) + " of " + std::to_string(steps) +
         " calls at once. " + std::to_string(calls.reached) + " reached the tool and " + std::to_string(calls.failed) +
         " of those failed, costing " + std::to_string(calls.waited) + " in timeouts");
}

ALGOVIZ_TOPIC("agents/circuit-breaker", run)

}  // namespace
