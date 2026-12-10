// Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
// philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
// for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
// Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
// most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum At { kThinking, kHungry, kHasFirst, kEating, kDone };
constexpr int kMaxSteps = 300;  // the scheduler stops here even if some philosopher has not finished

// Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher
// i's left and fork i + 1 (mod n) on the right.
class Table {
 public:
  Table(TracedGraph& g, std::string strategy, int meals, std::uint64_t seed, Tracer& t)
      : g_(&g), n_(g.size() / 2), strategy_(std::move(strategy)), meals_(meals), prng_(seed), t_(&t) {
    const auto count = static_cast<std::size_t>(n_);
    at_.assign(count, kThinking);
    eaten_.assign(count, 0);
    holder_.assign(count, -1);  // who holds each fork, -1 if it is on the table
    for (int i = 0; i < n_; i++) g.set_value(i, 0);
  }

  // Run until everyone has eaten their meals. Return false if they deadlock.
  bool dine() {
    for (int step = 0; step < kMaxSteps; step++) {
      std::vector<int> hungry;
      for (int i = 0; i < n_; i++) {
        if (at_[idx(i)] != kDone) hungry.push_back(i);
      }
      if (hungry.empty()) {
        t_->note("Every philosopher has eaten " + std::to_string(meals_) + " times");
        return true;
      }
      std::vector<int> ready;
      for (int i : hungry) {
        if (can_move(i)) ready.push_back(i);
      }
      if (ready.empty()) {
        deadlock(hungry);
        return false;
      }
      take_step(ready[idx(prng_.next_int(static_cast<int>(ready.size())))]);
    }
    return true;
  }

 private:
  static std::size_t idx(int i) { return static_cast<std::size_t>(i); }

  // The fork philosopher i picks up first, and the one second.
  std::pair<int, int> forks(int i) const {
    int left = i;
    int right = (i + 1) % n_;
    if (strategy_ == "ordered" && right < left) return {right, left};  // always the lower-numbered fork first
    return {left, right};
  }

  // The fork philosopher i is waiting for, or -1.
  int wanted(int i) const {
    auto [first, second] = forks(i);
    if (at_[idx(i)] == kHungry) return first;
    if (at_[idx(i)] == kHasFirst) return second;
    return -1;
  }

  bool can_move(int i) const {
    if (at_[idx(i)] == kDone) return false;
    if (at_[idx(i)] == kThinking) return strategy_ != "waiter" || seated_ < n_ - 1;
    int fork = wanted(i);
    return fork < 0 || holder_[idx(fork)] < 0;
  }

  // Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the other,
  // finish eating and put both down.
  void take_step(int i) {
    TracedGraph& g = *g_;
    const int n = n_;
    auto [first, second] = forks(i);
    At& at = at_[idx(i)];
    if (at == kThinking) {
      if (strategy_ == "waiter") {
        seated_++;
        t_->set("seated", seated_);
      }
      at = kHungry;
      g.mark_node(i, "frontier");
      g.mark_edge(i, n + first, "active");
    } else if (at == kHungry) {
      holder_[idx(first)] = i;
      g.mark_edge(i, n + first, "path");
      at = kHasFirst;
      g.mark_edge(i, n + second, "active");
    } else if (at == kHasFirst) {
      holder_[idx(second)] = i;
      g.mark_edge(i, n + second, "path");
      at = kEating;
      g.mark_node(i, "done");
    } else {  // eating: finish, and put both forks down
      holder_[idx(first)] = -1;
      holder_[idx(second)] = -1;
      g.mark_edge(i, n + first, "idle");
      g.mark_edge(i, n + second, "idle");
      eaten_[idx(i)]++;
      g.set_value(i, eaten_[idx(i)]);
      if (strategy_ == "waiter") {
        seated_--;
        t_->set("seated", seated_);
      }
      at = eaten_[idx(i)] == meals_ ? kDone : kThinking;
      g.mark_node(i, at == kDone ? "visited" : "idle");
    }
  }

  // Nobody can move: mark the forks everyone is waiting for.
  void deadlock(const std::vector<int>& hungry) {
    for (int i : hungry) {
      int fork = wanted(i);
      if (fork >= 0) g_->mark_edge(i, n_ + fork, "pivot");
    }
    t_->note("Deadlock: every philosopher holds one fork and waits for a fork another one holds");
  }

  TracedGraph* g_;
  int n_;
  std::string strategy_;
  int meals_;
  Prng prng_;
  Tracer* t_;
  std::vector<At> at_;
  std::vector<int> eaten_;
  std::vector<int> holder_;
  int seated_ = 0;  // for the waiter: how many philosophers are at the table
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Hungry");
  t.legend("done", "Eating");
  t.legend("visited", "Finished");
  t.legend("active", "Reaching for");
  t.legend("path", "Holding");
  t.legend("pivot", "Waiting for ever");
  TracedGraph g = t.graph("table", input["table"]);
  Table table(g, input["strategy"].as_string(), static_cast<int>(input["meals"].as_int()),
              static_cast<std::uint64_t>(input["seed"].as_int()), t);
  table.dine();
}

ALGOVIZ_TOPIC("systems/dining-philosophers", run)

}  // namespace
