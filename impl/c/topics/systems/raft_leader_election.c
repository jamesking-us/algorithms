// Raft leader election: servers count time in terms. A follower that hears nothing from a leader
// for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
// others for their votes. Each server votes at most once per term, so at most one candidate can win
// a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
// splits, the candidates time out again, at different random moments, and the next term decides.
#include "algoviz/topic.h"

typedef enum { FOLLOWER, CANDIDATE, LEADER, DOWN } Role;
enum { VOTED_FOR = 0, VOTES = 1, TIMEOUT = 2 };  // the columns of the servers table
typedef enum { REQUEST, VOTE, HEARTBEAT } Kind;

typedef struct {
  Kind kind;
  int sender;
  int receiver;
  int term;
  bool granted;
  int arrives;
} Message;
typedef AV_VEC(Message) Messages;

// [server, tick it goes down, tick it comes back]
typedef struct {
  int server;
  int down;
  int up;
} Crash;

static const char *join(const AvStrs *names) {
  const char *out = "";
  for (int k = 0; k < names->len; k++) {
    out = av_format("%s%s%s", out, k > 0 ? ", " : "", names->items[k]);
  }
  return out;
}

typedef struct {
  AvGraph *g;
  AvTracer *t;
  AvPrng prng;
  int timeout;    // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
  int spread;
  int heartbeat;  // ticks between a leader's heartbeats
  int delay;      // a message takes 1 .. delay ticks
  int n;
  int now;
  int *term;
  Role *role;
  int *voted_for;
  int *votes;
  int *deadline;  // when the election timer fires
  int *next_heartbeat;
  Messages in_flight;  // in the order they were sent
  AvGrid *servers;
} Raft;

// Wait a fresh random time before suspecting the leader is gone.
static void reset_timer(Raft *raft, int i) {
  raft->deadline[i] = raft->now + raft->timeout + av_prng_next_int(&raft->prng, raft->spread);
  av_grid_set(raft->servers, i, TIMEOUT, raft->deadline[i]);
}

static Raft *new_raft(AvGraph *g, AvTracer *t, uint64_t seed, int timeout, int spread, int heartbeat, int delay) {
  Raft *raft = AV_NEW(Raft, 1);
  raft->g = g;
  raft->t = t;
  raft->prng = av_prng(seed);
  raft->timeout = timeout;
  raft->spread = spread;
  raft->heartbeat = heartbeat;
  raft->delay = delay;
  const int n = av_graph_size(g);
  raft->n = n;
  raft->term = AV_NEW(int, n);
  raft->role = AV_NEW(Role, n);  // zeroed: FOLLOWER
  raft->voted_for = AV_NEW(int, n);
  for (int i = 0; i < n; i++) raft->voted_for[i] = -1;
  raft->votes = AV_NEW(int, n);
  raft->deadline = AV_NEW(int, n);
  raft->next_heartbeat = AV_NEW(int, n);
  const char **labels = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) labels[i] = av_graph_label(g, i);
  const char *columns[] = {"voted for", "votes", "timeout"};
  raft->servers = av_table(t, "servers", labels, n, columns, 3);
  for (int i = 0; i < n; i++) {
    av_graph_set_value(g, i, 0);  // every server starts in term 0
    reset_timer(raft, i);
  }
  return raft;
}

static void send_message(Raft *raft, Kind kind, int sender, int receiver, bool granted) {
  const int arrives = raft->now + 1 + av_prng_next_int(&raft->prng, raft->delay);
  av_push(&raft->in_flight, (Message){kind, sender, receiver, raft->term[sender], granted, arrives});
}

// Server i is in a new term and has not voted in it.
static void forget_vote(Raft *raft, int i) {
  const int v = raft->voted_for[i];
  if (v == -1) return;
  if (v != i && raft->voted_for[v] != i) {
    av_graph_mark_edge(raft->g, i, v, "idle");
  }
  raft->voted_for[i] = -1;
  av_grid_clear(raft->servers, i, VOTED_FOR);
}

// A message carries a newer term: adopt it and become a follower.
static void adopt_term(Raft *raft, int i, int term) {
  raft->term[i] = term;
  av_graph_set_value(raft->g, i, term);
  forget_vote(raft, i);
  if (raft->role[i] != FOLLOWER) {
    if (raft->role[i] == LEADER) reset_timer(raft, i);
    raft->role[i] = FOLLOWER;
    av_graph_mark_node(raft->g, i, "idle");
    av_grid_clear(raft->servers, i, VOTES);
  }
}

static void start_election(Raft *raft, int i) {
  raft->term[i]++;
  av_graph_set_value(raft->g, i, raft->term[i]);
  forget_vote(raft, i);
  raft->role[i] = CANDIDATE;
  av_graph_mark_node(raft->g, i, "frontier");
  raft->voted_for[i] = i;  // a candidate votes for itself
  av_grid_set(raft->servers, i, VOTED_FOR, i + 1);
  raft->votes[i] = 1;
  av_grid_set(raft->servers, i, VOTES, 1);
  reset_timer(raft, i);
  for (int j = 0; j < raft->n; j++) {
    if (j != i) send_message(raft, REQUEST, i, j, false);
  }
}

static void become_leader(Raft *raft, int i) {
  raft->role[i] = LEADER;
  av_graph_mark_node(raft->g, i, "done");
  av_grid_clear(raft->servers, i, TIMEOUT);  // a leader does not wait for anyone
  av_notef(raft->t, "%s has %d of %d votes: leader of term %d", av_graph_label(raft->g, i), raft->votes[i], raft->n,
           raft->term[i]);
  raft->next_heartbeat[i] = raft->now;
}

static void deliver(Raft *raft, Message m) {
  const int r = m.receiver;
  if (raft->role[r] == DOWN) return;  // lost: nobody is listening
  av_graph_inspect(raft->g, m.sender, r);
  if (m.term > raft->term[r]) adopt_term(raft, r, m.term);
  if (m.kind == REQUEST) {
    const bool granted = m.term == raft->term[r] && (raft->voted_for[r] == -1 || raft->voted_for[r] == m.sender);
    if (granted) {
      raft->voted_for[r] = m.sender;
      av_grid_set(raft->servers, r, VOTED_FOR, m.sender + 1);
      av_graph_mark_edge(raft->g, r, m.sender, "tree");
      reset_timer(raft, r);
    }
    send_message(raft, VOTE, r, m.sender, granted);
  } else if (m.kind == VOTE) {
    if (raft->role[r] == CANDIDATE && m.term == raft->term[r] && m.granted) {
      raft->votes[r]++;
      av_grid_set(raft->servers, r, VOTES, raft->votes[r]);
      if (2 * raft->votes[r] > raft->n) become_leader(raft, r);
    }
  } else if (m.term == raft->term[r]) {  // a heartbeat from the leader of this term
    if (raft->role[r] == CANDIDATE) {
      raft->role[r] = FOLLOWER;  // someone else won
      av_graph_mark_node(raft->g, r, "idle");
      av_grid_clear(raft->servers, r, VOTES);
    }
    reset_timer(raft, r);
  }
}

// Is there anything to see at this tick: a message arriving, a timer firing, a crash?
static bool busy(const Raft *raft, const Crash *crashes, int ncrashes) {
  for (int k = 0; k < raft->in_flight.len; k++) {
    if (raft->in_flight.items[k].arrives == raft->now) return true;
  }
  for (int i = 0; i < raft->n; i++) {
    if ((raft->role[i] == FOLLOWER || raft->role[i] == CANDIDATE) && raft->deadline[i] == raft->now) return true;
  }
  for (int k = 0; k < ncrashes; k++) {
    if (crashes[k].down == raft->now || crashes[k].up == raft->now) return true;
  }
  return false;
}

// One unit of time: crashes and restarts, then messages that arrive, then timers that fire, then
// heartbeats that are due.
static void tick(Raft *raft, const Crash *crashes, int ncrashes) {
  AvGraph *g = raft->g;
  AvTracer *t = raft->t;
  raft->now++;
  if (busy(raft, crashes, ncrashes)) {
    av_set(t, "time", av_int(raft->now));
  }
  for (int k = 0; k < ncrashes; k++) {
    const int server = crashes[k].server;
    if (crashes[k].down == raft->now) {
      raft->role[server] = DOWN;
      av_graph_mark_node(g, server, "rejected");
      av_grid_clear(raft->servers, server, VOTES);
      av_grid_clear(raft->servers, server, TIMEOUT);
      av_notef(t, "%s crashes", av_graph_label(g, server));
    } else if (crashes[k].up == raft->now) {
      raft->role[server] = FOLLOWER;  // it remembers its term and its vote, nothing else
      av_graph_mark_node(g, server, "idle");
      reset_timer(raft, server);
      av_notef(t, "%s restarts as a follower in term %d", av_graph_label(g, server), raft->term[server]);
    }
  }
  Messages arriving = {0};
  Messages later = {0};
  for (int k = 0; k < raft->in_flight.len; k++) {
    const Message m = raft->in_flight.items[k];
    if (m.arrives == raft->now) {
      av_push(&arriving, m);
    } else {
      av_push(&later, m);
    }
  }
  raft->in_flight = later;
  for (int k = 0; k < arriving.len; k++) {
    deliver(raft, arriving.items[k]);
  }
  AvStrs standing = {0};
  AvStrs retrying = {0};
  for (int i = 0; i < raft->n; i++) {
    if (raft->role[i] == FOLLOWER && raft->deadline[i] == raft->now) av_push(&standing, av_graph_label(g, i));
    if (raft->role[i] == CANDIDATE && raft->deadline[i] == raft->now) av_push(&retrying, av_graph_label(g, i));
  }
  if (standing.len == 1) {
    av_notef(t, "%s hears from no leader before its timeout and stands for election", standing.items[0]);
  } else if (standing.len > 0) {
    av_notef(t, "%s hear from no leader before their timeouts and stand for election", join(&standing));
  }
  if (retrying.len > 0) {
    av_notef(t, "Split vote: %s won no majority in time and stand again in a new term", join(&retrying));
  }
  for (int i = 0; i < raft->n; i++) {
    if ((raft->role[i] == FOLLOWER || raft->role[i] == CANDIDATE) && raft->deadline[i] == raft->now) {
      start_election(raft, i);
    }
  }
  for (int i = 0; i < raft->n; i++) {
    if (raft->role[i] == LEADER && raft->next_heartbeat[i] == raft->now) {
      for (int j = 0; j < raft->n; j++) {
        if (j != i) send_message(raft, HEARTBEAT, i, j, false);
      }
      raft->next_heartbeat[i] = raft->now + raft->heartbeat;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Candidate");
  av_legend(t, "done", "Leader");
  av_legend(t, "rejected", "Down");
  av_legend(t, "tree", "Vote");
  AvGraph *g = av_graph(t, "cluster", av_get(input, "graph"), NULL);
  const AvJson *crash_list = av_get(input, "crashes");
  const int ncrashes = av_len(crash_list);
  Crash *crashes = AV_NEW(Crash, ncrashes);
  for (int k = 0; k < ncrashes; k++) {
    const AvJson *crash = av_at(crash_list, k);
    crashes[k] = (Crash){(int)av_at_int(crash, 0), (int)av_at_int(crash, 1), (int)av_at_int(crash, 2)};
  }
  Raft *raft = new_raft(g, t, (uint64_t)av_get_int(input, "seed"), (int)av_get_int(input, "timeout"),
                        (int)av_get_int(input, "spread"), (int)av_get_int(input, "heartbeat"),
                        (int)av_get_int(input, "delay"));
  const int ticks = (int)av_get_int(input, "ticks");
  for (int k = 0; k < ticks; k++) {
    tick(raft, crashes, ncrashes);
  }
}

ALGOVIZ_TOPIC("systems/raft-leader-election", run);
