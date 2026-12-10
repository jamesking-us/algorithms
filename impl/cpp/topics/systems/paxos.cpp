// Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
// proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
// acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
// last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
// with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
// accepted by a majority is chosen, and every later proposal carries it.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Phase { IDLE, PREPARING, ACCEPTING, BACKING_OFF, LEARNED };  // what a proposer is doing
enum Kind { PREPARE, PROMISE, ACCEPT, ACCEPTED, REJECT };
constexpr int NUMBER = 0, PROMISES = 1, ACCEPTS = 2, VALUE = 3;  // the columns of the proposers table
constexpr int PROMISED = 0, ACCEPTED_NUMBER = 1, ACCEPTED_VALUE = 2;  // the columns of the acceptors table

struct Message {
  Kind kind;
  int proposer;
  int acceptor;
  int number;  // the proposal it is about
  int value;   // the value to accept, or in a promise the value already accepted
  int other;   // in a promise, the number already accepted; in a rejection, the number promised
  int arrives;

  std::string text() const {
    const std::string n = std::to_string(number);
    switch (kind) {
      case PREPARE:
        return "prepare " + n;
      case PROMISE:
        return "promise " + n + (other > 0 ? " [" + std::to_string(other) + ": " + std::to_string(value) + "]" : "");
      case ACCEPT:
        return "accept " + n + ": " + std::to_string(value);
      case ACCEPTED:
        return "accepted " + n;
      default:
        return "reject " + n + " < " + std::to_string(other);
    }
  }
};

std::vector<std::string> labels(const TracedGraph& g, int from, int count) {
  std::vector<std::string> out;
  for (int k = 0; k < count; k++) out.push_back(g.label(from + k));
  return out;
}

class Paxos {
 public:
  Paxos(TracedGraph& g, Tracer& t, const std::vector<int>& values, const std::vector<std::vector<int>>& delays,
        const std::vector<int>& retry, const std::vector<int>& down)
      : g_(g),
        t_(t),
        proposers_(static_cast<int>(values.size())),
        acceptors_(g.size() - proposers_),
        majority_(acceptors_ / 2 + 1),
        own_(values),
        delays_(delays),
        retry_(retry),
        down_(down),
        phase_(proposers_, IDLE),
        number_(proposers_, 0),
        highest_seen_(proposers_, 0),
        best_(proposers_, 0),
        retry_at_(proposers_, -1),
        ptable_(t.table("proposers", labels(g, 0, proposers_), {"number", "promises", "accepts", "value"})),
        // What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
        atable_(t.table("acceptors", labels(g, proposers_, acceptors_), {"promised", "accepted", "value"})) {
    for (int a : down) g.mark_node(proposers_ + a, "pivot");
  }

  // One unit of time: proposers that start or retry, then messages that arrive.
  void tick(const std::vector<int>& starts) {
    now_++;
    if (busy(starts)) {
      t_.set("time", now_);
    }
    for (int p = 0; p < proposers_; p++) {
      if (starts[p] == now_ || (retry_at_[p] == now_ && phase_[p] == BACKING_OFF)) prepare(p);
    }
    std::vector<Message> arriving;
    std::vector<Message> later;
    for (const Message& m : in_flight_) {
      (m.arrives == now_ ? arriving : later).push_back(m);
    }
    in_flight_ = later;
    for (const Message& m : arriving) {
      deliver(m);
    }
  }

 private:
  void send(Kind kind, int p, int a, int number, int value, int other) {
    const Message m{kind, p, a, number, value, other, now_ + delays_[p][a]};
    in_flight_.push_back(m);
    g_.label_edge(p, proposers_ + a, m.text());
  }

  // Label the link between p and a with the oldest message still on it, if any.
  void show_link(int p, int a) {
    for (const Message& m : in_flight_) {
      if (m.proposer == p && m.acceptor == a) {
        g_.label_edge(p, proposers_ + a, m.text());
        return;
      }
    }
    g_.clear_edge_label(p, proposers_ + a);
  }

  // Phase 1: take a number higher than any seen, and ask every acceptor for a promise.
  void prepare(int p) {
    int n = p + 1;
    while (n <= highest_seen_[p]) {
      n += proposers_;  // proposer p owns the numbers p + 1, p + 1 + proposers, ...
    }
    number_[p] = n;
    highest_seen_[p] = n;
    phase_[p] = PREPARING;
    best_[p] = 0;
    ptable_.set(p, NUMBER, n);
    ptable_.set(p, PROMISES, 0);
    ptable_.clear(p, ACCEPTS);
    ptable_.clear(p, VALUE);
    g_.mark_node(p, "frontier");
    t_.note(g_.label(p) + " starts proposal " + std::to_string(n) +
            ": it asks the acceptors to promise to ignore any proposal numbered below " + std::to_string(n));
    for (int a = 0; a < acceptors_; a++) {
      send(PREPARE, p, a, n, 0, 0);
    }
  }

  void on_prepare(const Message& m) {
    const int a = m.acceptor;
    const int promised = atable_.get(a, PROMISED);
    if (m.number > promised) {
      atable_.set(a, PROMISED, m.number);
      const int accepted = atable_.get(a, ACCEPTED_NUMBER);
      const int value = atable_.get(a, ACCEPTED_VALUE);
      if (accepted == 0) g_.mark_node(proposers_ + a, "visited");
      send(PROMISE, m.proposer, a, m.number, value, accepted);
    } else {
      send(REJECT, m.proposer, a, m.number, 0, promised);
    }
  }

  void on_promise(const Message& m) {
    const int p = m.proposer;
    if (phase_[p] != PREPARING || m.number != number_[p]) return;  // a late reply to a round it has left
    const int promises = ptable_.get(p, PROMISES) + 1;
    ptable_.set(p, PROMISES, promises);
    if (m.other > best_[p]) {  // the acceptor had accepted something: remember the highest such
      best_[p] = m.other;
      ptable_.set(p, VALUE, m.value);
    }
    if (promises < majority_) return;
    // Phase 2: propose the value of the highest-numbered proposal reported, or our own.
    const std::string& name = g_.label(p);
    if (best_[p] == 0) {
      ptable_.set(p, VALUE, own_[p]);
      t_.note(name + " has promises from a majority, and none of them has accepted anything: it may propose its "
              "own value, " + std::to_string(own_[p]));
    } else {
      const int reported = ptable_.value(p, VALUE);
      t_.note(name + " has promises from a majority. The highest proposal they report as accepted is " +
              std::to_string(best_[p]) + " with value " + std::to_string(reported) + ", so " + name +
              " must propose " + std::to_string(reported) + ", not a value of its own");
    }
    const int value = ptable_.get(p, VALUE);
    phase_[p] = ACCEPTING;
    ptable_.set(p, ACCEPTS, 0);
    g_.mark_node(p, "active");
    for (int a = 0; a < acceptors_; a++) {
      send(ACCEPT, p, a, number_[p], value, 0);
    }
  }

  void on_accept(const Message& m) {
    const int a = m.acceptor;
    const int promised = atable_.get(a, PROMISED);
    if (m.number >= promised) {
      atable_.set(a, PROMISED, m.number);
      atable_.set(a, ACCEPTED_NUMBER, m.number);
      atable_.set(a, ACCEPTED_VALUE, m.value);
      g_.mark_node(proposers_ + a, "path");
      send(ACCEPTED, m.proposer, a, m.number, m.value, 0);
    } else {
      send(REJECT, m.proposer, a, m.number, 0, promised);
    }
  }

  void on_accepted(const Message& m) {
    const int p = m.proposer;
    if (phase_[p] != ACCEPTING || m.number != number_[p]) return;
    const int accepts = ptable_.get(p, ACCEPTS) + 1;
    ptable_.set(p, ACCEPTS, accepts);
    if (accepts == majority_) {
      phase_[p] = LEARNED;
      g_.mark_node(p, "done");
      if (chosen_ == 0) {
        chosen_ = m.value;
        t_.set("chosen", m.value);
        t_.note("A majority has accepted proposal " + std::to_string(m.number) + ": the value " +
                std::to_string(m.value) + " is chosen, and every later proposal will carry it");
      } else {
        t_.note("A majority has accepted proposal " + std::to_string(m.number) + " too, with the same value " +
                std::to_string(m.value) + ": " + g_.label(p) + " learns it");
      }
    }
  }

  void on_reject(const Message& m) {
    const int p = m.proposer;
    highest_seen_[p] = std::max(highest_seen_[p], m.other);
    if ((phase_[p] != PREPARING && phase_[p] != ACCEPTING) || m.number != number_[p]) return;
    phase_[p] = BACKING_OFF;
    retry_at_[p] = now_ + retry_[p];
    g_.mark_node(p, "rejected");
    t_.note(g_.label(proposers_ + m.acceptor) + " has promised " + std::to_string(m.other) +
            ", so it rejects proposal " + std::to_string(m.number) + ": " + g_.label(p) +
            " gives up this round and tries again in " + std::to_string(retry_[p]) + " ticks");
  }

  void deliver(const Message& m) {
    show_link(m.proposer, m.acceptor);
    const bool to_acceptor = m.kind == PREPARE || m.kind == ACCEPT;
    if (to_acceptor && std::find(down_.begin(), down_.end(), m.acceptor) != down_.end()) {
      return;  // lost: the acceptor has crashed
    }
    if (to_acceptor) {
      g_.inspect(m.proposer, proposers_ + m.acceptor);
    } else {
      g_.inspect(proposers_ + m.acceptor, m.proposer);
    }
    switch (m.kind) {
      case PREPARE:
        on_prepare(m);
        break;
      case PROMISE:
        on_promise(m);
        break;
      case ACCEPT:
        on_accept(m);
        break;
      case ACCEPTED:
        on_accepted(m);
        break;
      default:
        on_reject(m);
    }
  }

  // Is there anything to see at this tick: a proposer starting, a message arriving?
  bool busy(const std::vector<int>& starts) const {
    for (int p = 0; p < proposers_; p++) {
      if (starts[p] == now_ || retry_at_[p] == now_) return true;
    }
    for (const Message& m : in_flight_) {
      if (m.arrives == now_) return true;
    }
    return false;
  }

  TracedGraph& g_;
  Tracer& t_;
  int proposers_;  // nodes 0 .. proposers - 1 propose; the rest accept
  int acceptors_;
  int majority_;
  std::vector<int> own_;                  // the value each proposer would like chosen
  std::vector<std::vector<int>> delays_;  // delays[p][a]: ticks a message takes between proposer p and acceptor a
  std::vector<int> retry_;                // ticks a rejected proposer waits before it tries a higher number
  std::vector<int> down_;                 // acceptors that have crashed: messages to them are lost
  int now_ = 0;
  std::vector<Phase> phase_;
  std::vector<int> number_;
  std::vector<int> highest_seen_;  // the highest number it has heard of
  std::vector<int> best_;          // the highest accepted number reported in promises this round
  std::vector<int> retry_at_;
  std::vector<Message> in_flight_;  // in the order they were sent
  int chosen_ = 0;                  // the chosen value once a proposer has learned it; values are positive
  TracedGrid ptable_;
  TracedGrid atable_;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Preparing");
  t.legend("active", "Accepting");
  t.legend("done", "Learned");
  t.legend("rejected", "Backing off");
  t.legend("visited", "Promised");
  t.legend("path", "Accepted");
  t.legend("pivot", "Down");
  TracedGraph g = t.graph("cluster", input["graph"]);
  std::vector<std::vector<int>> delays;
  for (const Json& row : input["delays"].as_array()) delays.push_back(row.as_int_vector());
  // Run for the given number of ticks. Proposer p starts at tick starts[p] (never if -1) and would like
  // values[p] chosen.
  const std::vector<int> starts = input["starts"].as_int_vector();
  Paxos paxos(g, t, input["values"].as_int_vector(), delays, input["retry"].as_int_vector(),
              input["down"].as_int_vector());
  const int ticks = static_cast<int>(input["ticks"].as_int());
  for (int k = 0; k < ticks; k++) {
    paxos.tick(starts);
  }
}

ALGOVIZ_TOPIC("systems/paxos", run)

}  // namespace
