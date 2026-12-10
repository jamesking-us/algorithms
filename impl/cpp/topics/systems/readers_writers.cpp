// A readers-writers lock: any number of readers may hold it together, but a writer holds it
// alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
// overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
// while a writer is waiting, so a stream of writers can starve the readers instead. The threads
// follow a script: each arrives at a given tick and holds the lock for a given number of ticks.
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Row { kReading, kWriting, kReadersWaiting, kWritersWaiting };  // rows of the lock table
enum State { kArriving, kWaiting, kHolding, kFinished };

std::vector<std::string> tick_labels(int ticks) {
  std::vector<std::string> labels;
  for (int tick = 0; tick < ticks; tick++) labels.push_back(std::to_string(tick));
  return labels;
}

class Lock {
 public:
  Lock(std::string policy, const Json& threads, int ticks, Tracer& t)
      : policy_(std::move(policy)),
        t_(&t),
        lock_(t.table("lock", {"reading", "writing", "readers waiting", "writers waiting"}, {"count"})),
        ticks_(ticks) {
    for (const Json& thread : threads.as_array()) {
      names_.push_back(thread[0].as_string());
      writes_.push_back(thread[1].as_string() == "write");
      arrive_.push_back(static_cast<int>(thread[2].as_int()));
      hold_.push_back(static_cast<int>(thread[3].as_int()));
    }
    timeline_ = std::make_unique<TracedGrid>(t.table("timeline", names_, tick_labels(ticks)));
    state_.assign(names_.size(), kArriving);
    until_.assign(names_.size(), 0);  // the tick at which a holder lets go
    for (int row = 0; row < 4; row++) lock_.set(row, 0, 0);
  }

  // Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did.
  std::vector<int> simulate() {
    const int n = static_cast<int>(names_.size());
    std::vector<int> got(names_.size(), -1);
    for (int now = 0; now < ticks_; now++) {
      bool all_finished = true;
      for (State state : state_) all_finished = all_finished && state == kFinished;
      if (all_finished) break;
      t_->set("tick", now);
      for (int i = 0; i < n; i++) {  // holders whose time is up let go
        if (state_[at(i)] == kHolding && until_[at(i)] == now) {
          state_[at(i)] = kFinished;
          if (writes_[at(i)]) {
            count(kWriting, 0);
          } else {
            count(kReading, counts_[kReading] - 1);
          }
        }
      }
      for (int i = 0; i < n; i++) {  // new arrivals queue up
        if (state_[at(i)] == kArriving && arrive_[at(i)] == now) {
          state_[at(i)] = kWaiting;
          (writes_[at(i)] ? writers_ : readers_).push_back(i);
        }
      }
      count(kReadersWaiting, static_cast<int>(readers_.size()));
      count(kWritersWaiting, static_cast<int>(writers_.size()));
      admit(now);
      count(kReadersWaiting, static_cast<int>(readers_.size()));
      count(kWritersWaiting, static_cast<int>(writers_.size()));
      for (int i = 0; i < n; i++) {  // this tick's column of the timeline
        if (state_[at(i)] == kHolding) {
          if (got[at(i)] < 0) got[at(i)] = now;
          timeline_->mark(i, now, writes_[at(i)] ? "target" : "done");
        } else if (state_[at(i)] == kWaiting) {
          timeline_->mark(i, now, "frontier");
        }
      }
    }
    for (int i = 0; i < n; i++) {
      if (got[at(i)] < 0 && state_[at(i)] == kWaiting) {
        t_->note(names_[at(i)] + " has waited since tick " + std::to_string(arrive_[at(i)]) +
                 " and never got the lock: it is starved");
      }
    }
    return got;
  }

 private:
  static std::size_t at(int i) { return static_cast<std::size_t>(i); }

  // Show a new value in the lock table if it changed.
  void count(Row row, int value) {
    if (counts_[row] != value) {
      counts_[row] = value;
      lock_.set(row, 0, value);
    }
  }

  void grant(int i, int now) {
    state_[at(i)] = kHolding;
    until_[at(i)] = now + hold_[at(i)];
    if (writes_[at(i)]) {
      count(kWriting, 1);
    } else {
      count(kReading, counts_[kReading] + 1);
    }
  }

  static int pop_front(std::deque<int>& queue) {
    int first = queue.front();
    queue.pop_front();
    return first;
  }

  // Let in whoever the policy allows.
  void admit(int now) {
    if (policy_ == "writers" && !writers_.empty()) {
      // A waiting writer goes next, and no new reader may pass it.
      if (lock_.get(kWriting, 0) == 0 && lock_.get(kReading, 0) == 0) grant(pop_front(writers_), now);
      return;
    }
    if (!readers_.empty() && lock_.get(kWriting, 0) == 0) {
      while (!readers_.empty()) grant(pop_front(readers_), now);  // readers share: all of them go in together
    }
    if (!writers_.empty() && lock_.get(kWriting, 0) == 0 && lock_.get(kReading, 0) == 0) {
      grant(pop_front(writers_), now);
    }
  }

  std::string policy_;
  Tracer* t_;
  TracedGrid lock_;
  std::unique_ptr<TracedGrid> timeline_;
  int ticks_;
  std::vector<std::string> names_;
  std::vector<bool> writes_;
  std::vector<int> arrive_;
  std::vector<int> hold_;
  std::vector<State> state_;
  std::vector<int> until_;
  std::deque<int> readers_;  // waiting readers, first come first
  std::deque<int> writers_;  // waiting writers, first come first
  int counts_[4] = {0, 0, 0, 0};  // what the lock table shows
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Reading");
  t.legend("target", "Writing");
  t.legend("frontier", "Waiting");
  Lock lock(input["policy"].as_string(), input["threads"], static_cast<int>(input["ticks"].as_int()), t);
  lock.simulate();
}

ALGOVIZ_TOPIC("systems/readers-writers", run)

}  // namespace
