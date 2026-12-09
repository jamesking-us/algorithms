// Raft leader election: servers count time in terms. A follower that hears nothing from a leader
// for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
// others for their votes. Each server votes at most once per term, so at most one candidate can win
// a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
// splits, the candidates time out again, at different random moments, and the next term decides.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Role { FOLLOWER, CANDIDATE, LEADER, DOWN };
constexpr int VOTED_FOR = 0, VOTES = 1, TIMEOUT = 2;  // the columns of the servers table
enum Kind { REQUEST, VOTE, HEARTBEAT };

struct Message {
  Kind kind;
  int sender;
  int receiver;
  int term;
  bool granted;
  int arrives;
};

// [server, tick it goes down, tick it comes back]
struct Crash {
  int server;
  int down;
  int up;
};

std::string join(const std::vector<std::string>& names) {
  std::string out;
  for (std::size_t k = 0; k < names.size(); k++) {
    if (k > 0) out += ", ";
    out += names[k];
  }
  return out;
}

class Raft {
 public:
  Raft(TracedGraph& g, Tracer& t, std::uint64_t seed, int timeout, int spread, int heartbeat, int delay)
      : g_(g),
        t_(t),
        prng_(seed),
        timeout_(timeout),
        spread_(spread),
        heartbeat_(heartbeat),
        delay_(delay),
        n_(g.size()),
        term_(n_, 0),
        role_(n_, FOLLOWER),
        voted_for_(n_, -1),
        votes_(n_, 0),
        deadline_(n_, 0),
        next_heartbeat_(n_, 0),
        servers_(t.table("servers", labels(g), {"voted for", "votes", "timeout"})) {
    for (int i = 0; i < n_; i++) {
      g.set_value(i, 0);  // every server starts in term 0
      reset_timer(i);
    }
  }

  // One unit of time: crashes and restarts, then messages that arrive, then timers that fire, then
  // heartbeats that are due.
  void tick(const std::vector<Crash>& crashes) {
    now_++;
    if (busy(crashes)) {
      t_.set("time", now_);
    }
    for (const Crash& crash : crashes) {
      const int server = crash.server;
      if (crash.down == now_) {
        role_[server] = DOWN;
        g_.mark_node(server, "rejected");
        servers_.clear(server, VOTES);
        servers_.clear(server, TIMEOUT);
        t_.note(g_.label(server) + " crashes");
      } else if (crash.up == now_) {
        role_[server] = FOLLOWER;  // it remembers its term and its vote, nothing else
        g_.mark_node(server, "idle");
        reset_timer(server);
        t_.note(g_.label(server) + " restarts as a follower in term " + std::to_string(term_[server]));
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
    std::vector<std::string> standing;
    std::vector<std::string> retrying;
    for (int i = 0; i < n_; i++) {
      if (role_[i] == FOLLOWER && deadline_[i] == now_) standing.push_back(g_.label(i));
      if (role_[i] == CANDIDATE && deadline_[i] == now_) retrying.push_back(g_.label(i));
    }
    if (standing.size() == 1) {
      t_.note(standing[0] + " hears from no leader before its timeout and stands for election");
    } else if (!standing.empty()) {
      t_.note(join(standing) + " hear from no leader before their timeouts and stand for election");
    }
    if (!retrying.empty()) {
      t_.note("Split vote: " + join(retrying) + " won no majority in time and stand again in a new term");
    }
    for (int i = 0; i < n_; i++) {
      if ((role_[i] == FOLLOWER || role_[i] == CANDIDATE) && deadline_[i] == now_) {
        start_election(i);
      }
    }
    for (int i = 0; i < n_; i++) {
      if (role_[i] == LEADER && next_heartbeat_[i] == now_) {
        for (int j = 0; j < n_; j++) {
          if (j != i) send(HEARTBEAT, i, j);
        }
        next_heartbeat_[i] = now_ + heartbeat_;
      }
    }
  }

 private:
  static std::vector<std::string> labels(const TracedGraph& g) {
    std::vector<std::string> out;
    for (int i = 0; i < g.size(); i++) out.push_back(g.label(i));
    return out;
  }

  // Wait a fresh random time before suspecting the leader is gone.
  void reset_timer(int i) {
    deadline_[i] = now_ + timeout_ + prng_.next_int(spread_);
    servers_.set(i, TIMEOUT, deadline_[i]);
  }

  void send(Kind kind, int sender, int receiver, bool granted = false) {
    const int arrives = now_ + 1 + prng_.next_int(delay_);
    in_flight_.push_back({kind, sender, receiver, term_[sender], granted, arrives});
  }

  // Server i is in a new term and has not voted in it.
  void forget_vote(int i) {
    const int v = voted_for_[i];
    if (v == -1) return;
    if (v != i && voted_for_[v] != i) {
      g_.mark_edge(i, v, "idle");
    }
    voted_for_[i] = -1;
    servers_.clear(i, VOTED_FOR);
  }

  // A message carries a newer term: adopt it and become a follower.
  void adopt_term(int i, int term) {
    term_[i] = term;
    g_.set_value(i, term);
    forget_vote(i);
    if (role_[i] != FOLLOWER) {
      if (role_[i] == LEADER) reset_timer(i);
      role_[i] = FOLLOWER;
      g_.mark_node(i, "idle");
      servers_.clear(i, VOTES);
    }
  }

  void start_election(int i) {
    term_[i]++;
    g_.set_value(i, term_[i]);
    forget_vote(i);
    role_[i] = CANDIDATE;
    g_.mark_node(i, "frontier");
    voted_for_[i] = i;  // a candidate votes for itself
    servers_.set(i, VOTED_FOR, i + 1);
    votes_[i] = 1;
    servers_.set(i, VOTES, 1);
    reset_timer(i);
    for (int j = 0; j < n_; j++) {
      if (j != i) send(REQUEST, i, j);
    }
  }

  void become_leader(int i) {
    role_[i] = LEADER;
    g_.mark_node(i, "done");
    servers_.clear(i, TIMEOUT);  // a leader does not wait for anyone
    t_.note(g_.label(i) + " has " + std::to_string(votes_[i]) + " of " + std::to_string(n_) +
            " votes: leader of term " + std::to_string(term_[i]));
    next_heartbeat_[i] = now_;
  }

  void deliver(const Message& m) {
    const int r = m.receiver;
    if (role_[r] == DOWN) return;  // lost: nobody is listening
    g_.inspect(m.sender, r);
    if (m.term > term_[r]) adopt_term(r, m.term);
    if (m.kind == REQUEST) {
      const bool granted = m.term == term_[r] && (voted_for_[r] == -1 || voted_for_[r] == m.sender);
      if (granted) {
        voted_for_[r] = m.sender;
        servers_.set(r, VOTED_FOR, m.sender + 1);
        g_.mark_edge(r, m.sender, "tree");
        reset_timer(r);
      }
      send(VOTE, r, m.sender, granted);
    } else if (m.kind == VOTE) {
      if (role_[r] == CANDIDATE && m.term == term_[r] && m.granted) {
        votes_[r]++;
        servers_.set(r, VOTES, votes_[r]);
        if (2 * votes_[r] > n_) become_leader(r);
      }
    } else if (m.term == term_[r]) {  // a heartbeat from the leader of this term
      if (role_[r] == CANDIDATE) {
        role_[r] = FOLLOWER;  // someone else won
        g_.mark_node(r, "idle");
        servers_.clear(r, VOTES);
      }
      reset_timer(r);
    }
  }

  // Is there anything to see at this tick: a message arriving, a timer firing, a crash?
  bool busy(const std::vector<Crash>& crashes) const {
    for (const Message& m : in_flight_) {
      if (m.arrives == now_) return true;
    }
    for (int i = 0; i < n_; i++) {
      if ((role_[i] == FOLLOWER || role_[i] == CANDIDATE) && deadline_[i] == now_) return true;
    }
    for (const Crash& crash : crashes) {
      if (crash.down == now_ || crash.up == now_) return true;
    }
    return false;
  }

  TracedGraph& g_;
  Tracer& t_;
  Prng prng_;
  int timeout_;    // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
  int spread_;
  int heartbeat_;  // ticks between a leader's heartbeats
  int delay_;      // a message takes 1 .. delay ticks
  int n_;
  int now_ = 0;
  std::vector<int> term_;
  std::vector<Role> role_;
  std::vector<int> voted_for_;
  std::vector<int> votes_;
  std::vector<int> deadline_;  // when the election timer fires
  std::vector<int> next_heartbeat_;
  std::vector<Message> in_flight_;  // in the order they were sent
  TracedGrid servers_;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Candidate");
  t.legend("done", "Leader");
  t.legend("rejected", "Down");
  t.legend("tree", "Vote");
  TracedGraph g = t.graph("cluster", input["graph"]);
  std::vector<Crash> crashes;
  for (const Json& crash : input["crashes"].as_array()) {
    crashes.push_back({static_cast<int>(crash[0].as_int()), static_cast<int>(crash[1].as_int()),
                       static_cast<int>(crash[2].as_int())});
  }
  Raft raft(g, t, static_cast<std::uint64_t>(input["seed"].as_int()), static_cast<int>(input["timeout"].as_int()),
            static_cast<int>(input["spread"].as_int()), static_cast<int>(input["heartbeat"].as_int()),
            static_cast<int>(input["delay"].as_int()));
  const int ticks = static_cast<int>(input["ticks"].as_int());
  for (int k = 0; k < ticks; k++) {
    raft.tick(crashes);
  }
}

ALGOVIZ_TOPIC("systems/raft-leader-election", run)

}  // namespace
