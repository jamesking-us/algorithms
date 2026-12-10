// Bully leader election: every process has a distinct id, and the live process with the highest id
// should be coordinator. A process that finds the coordinator gone sends an election message to every
// process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
// and holds an election of its own. A process that hears no answer before its timeout has the highest
// live id: it becomes coordinator and announces it to everyone below.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum State { IDLE, ELECTING, WAITING, COORDINATOR, DOWN };
enum Kind { ELECTION, ANSWER, ANNOUNCE };
const char* const KIND_NAMES[] = {"election", "answer", "coordinator"};

struct Message {
  Kind kind;
  int sender;
  int receiver;
  int arrives;
};

// [process, tick it goes down, tick it comes back or -1]
struct Crash {
  int process;
  int down;
  int up;
};

// [process, tick it finds the coordinator gone]
struct Detection {
  int process;
  int at;
};

class Bully {
 public:
  Bully(TracedGraph& g, Tracer& t, std::uint64_t seed, int delay, int timeout)
      : g_(g),
        t_(t),
        prng_(seed),
        delay_(delay),
        timeout_(timeout),
        n_(g.size()),
        state_(n_, IDLE),
        coordinator_(n_, n_ - 1),
        deadline_(n_, -1) {
    for (int p = 0; p < n_; p++) {
      g.set_value(p, n_);  // everyone starts out following the highest id
    }
    state_[n_ - 1] = COORDINATOR;
    g.mark_node(n_ - 1, "done");
  }

  // One unit of time: crashes and restarts, then processes that notice the coordinator is gone, then
  // messages that arrive, then timers that run out.
  void tick(const std::vector<Crash>& crashes, const std::vector<Detection>& detections) {
    now_++;
    if (busy(crashes, detections)) {
      t_.set("time", now_);
    }
    for (const Crash& crash : crashes) {
      if (crash.down == now_) {
        state_[crash.process] = DOWN;
        deadline_[crash.process] = -1;
        g_.mark_node(crash.process, "rejected");
        t_.note(g_.label(crash.process) + " crashes");
      } else if (crash.up == now_) {
        t_.note(g_.label(crash.process) + " restarts and holds an election at once");
        start_election(crash.process);
      }
    }
    for (const Detection& detection : detections) {
      if (detection.at == now_ && state_[detection.process] == IDLE) {
        t_.note(g_.label(detection.process) + " gets no reply from coordinator " +
                g_.label(coordinator_[detection.process]) + " and starts an election");
        start_election(detection.process);
      }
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
    for (int p = 0; p < n_; p++) {
      if (deadline_[p] != now_) continue;
      if (state_[p] == ELECTING) {
        t_.note("No answer reached " + g_.label(p) + " within " + std::to_string(timeout_) +
                " ticks: no live process outranks it, so it is coordinator");
        become_coordinator(p);
      } else if (state_[p] == WAITING) {
        t_.note(g_.label(p) +
                " was answered but never told who won: the process above it must have failed, so it starts again");
        start_election(p);
      }
    }
  }

 private:
  void send(Kind kind, int sender, int receiver) {
    const int arrives = now_ + 1 + prng_.next_int(delay_);
    in_flight_.push_back({kind, sender, receiver, arrives});
    g_.label_edge(sender, receiver, KIND_NAMES[kind]);
  }

  // Label the link between u and v with the oldest message still on it, if any.
  void show_link(int u, int v) {
    for (const Message& m : in_flight_) {
      if ((m.sender == u && m.receiver == v) || (m.sender == v && m.receiver == u)) {
        g_.label_edge(u, v, KIND_NAMES[m.kind]);
        return;
      }
    }
    g_.clear_edge_label(u, v);
  }

  // Challenge every process with a higher id, and wait for an answer.
  void start_election(int p) {
    state_[p] = ELECTING;
    g_.mark_node(p, "frontier");
    deadline_[p] = now_ + timeout_;
    for (int q = p + 1; q < n_; q++) {
      send(ELECTION, p, q);
    }
  }

  void become_coordinator(int p) {
    state_[p] = COORDINATOR;
    deadline_[p] = -1;
    coordinator_[p] = p;
    g_.mark_node(p, "done");
    g_.set_value(p, p + 1);
    for (int q = 0; q < p; q++) {
      send(ANNOUNCE, p, q);
    }
  }

  void deliver(const Message& m) {
    show_link(m.sender, m.receiver);
    const int r = m.receiver;
    if (state_[r] == DOWN) return;  // lost: nobody is listening
    g_.inspect(m.sender, r);
    if (m.kind == ELECTION) {
      send(ANSWER, r, m.sender);  // "I am alive and outrank you"
      if (state_[r] == IDLE || state_[r] == COORDINATOR) start_election(r);
    } else if (m.kind == ANSWER) {
      if (state_[r] == ELECTING) {
        state_[r] = WAITING;  // someone higher is alive: wait for its announcement
        g_.mark_node(r, "visited");
        deadline_[r] = now_ + 2 * timeout_;  // the winner's own timeout and a round trip
      }
    } else {
      if (m.sender < r) {
        if (state_[r] == IDLE || state_[r] == COORDINATOR) {
          t_.note(g_.label(m.sender) + " claims to be coordinator, but " + g_.label(r) +
                  " has a higher id and challenges it");
          start_election(r);
        }
        return;
      }
      state_[r] = IDLE;
      deadline_[r] = -1;
      coordinator_[r] = m.sender;
      g_.mark_node(r, "idle");
      g_.set_value(r, m.sender + 1);
    }
  }

  // Is there anything to see at this tick: a message arriving, a timer firing, a crash?
  bool busy(const std::vector<Crash>& crashes, const std::vector<Detection>& detections) const {
    for (const Message& m : in_flight_) {
      if (m.arrives == now_) return true;
    }
    for (int p = 0; p < n_; p++) {
      if (deadline_[p] == now_) return true;
    }
    for (const Crash& crash : crashes) {
      if (crash.down == now_ || crash.up == now_) return true;
    }
    for (const Detection& detection : detections) {
      if (detection.at == now_) return true;
    }
    return false;
  }

  TracedGraph& g_;
  Tracer& t_;
  Prng prng_;
  int delay_;    // a message takes 1 .. delay ticks
  int timeout_;  // how long to wait for an answer: at least a round trip, 2 * delay
  int n_;        // process p has id p + 1
  int now_ = 0;
  std::vector<State> state_;
  std::vector<int> coordinator_;  // whom each process takes to be coordinator
  std::vector<int> deadline_;
  std::vector<Message> in_flight_;  // in the order they were sent
};

int as_int(const Json& value) { return static_cast<int>(value.as_int()); }

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Electing");
  t.legend("visited", "Outranked");
  t.legend("done", "Coordinator");
  t.legend("rejected", "Down");
  TracedGraph g = t.graph("processes", input["graph"]);
  std::vector<Crash> crashes;
  for (const Json& c : input["crashes"].as_array()) crashes.push_back({as_int(c[0]), as_int(c[1]), as_int(c[2])});
  std::vector<Detection> detections;
  for (const Json& d : input["detections"].as_array()) detections.push_back({as_int(d[0]), as_int(d[1])});
  Bully bully(g, t, static_cast<std::uint64_t>(input["seed"].as_int()), as_int(input["delay"]),
              as_int(input["timeout"]));
  const int ticks = as_int(input["ticks"]);
  for (int k = 0; k < ticks; k++) {
    bully.tick(crashes, detections);
  }
}

ALGOVIZ_TOPIC("systems/bully-election", run)

}  // namespace
