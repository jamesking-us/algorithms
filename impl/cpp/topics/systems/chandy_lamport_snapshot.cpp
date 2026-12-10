// Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
// over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
// every outgoing channel. A process that receives its first marker records its state, sends markers on
// all its outgoing channels, and starts recording what arrives on its other incoming channels; each
// channel's recording stops when the marker comes down it. What a channel recorded is what was in
// flight across the cut.
#include <deque>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int MARKER = -1;  // a message is a number of tokens, or the marker
constexpr int RECORDED = 0;  // the column of the snapshot table

struct Channel {
  int u;  // channel c runs from process u to process v
  int v;
};

std::vector<Channel> channels_of(const TracedGraph& g) {
  std::vector<Channel> out;
  for (const Edge& e : g.edges()) out.push_back({e.u, e.v});
  return out;
}

std::vector<std::string> row_labels(const TracedGraph& g, const std::vector<Channel>& channels) {
  std::vector<std::string> out;
  for (int p = 0; p < g.size(); p++) out.push_back(g.label(p));
  for (const Channel& c : channels) out.push_back(g.label(c.u) + " to " + g.label(c.v));
  return out;
}

class Snapshot {
 public:
  Snapshot(TracedGraph& g, Tracer& t, const std::vector<int>& tokens)
      : g_(g),
        t_(t),
        n_(g.size()),
        tokens_(tokens),
        channels_(channels_of(g)),
        queue_(channels_.size()),
        state_recorded_(n_, false),
        recording_(channels_.size(), false),
        snapshot_(t.table("snapshot", row_labels(g, channels_), {"recorded"})) {
    int total = 0;
    for (int p = 0; p < n_; p++) {
      g.set_value(p, tokens_[p]);
      total += tokens_[p];
    }
    t.set("tokens", total);
  }

  int channel(int u, int v) const {
    for (std::size_t c = 0; c < channels_.size(); c++) {
      if (channels_[c].u == u && channels_[c].v == v) return static_cast<int>(c);
    }
    return -1;
  }

  bool state_recorded(int p) const { return state_recorded_[p]; }
  int tokens(int p) const { return tokens_[p]; }
  TracedGrid& table() { return snapshot_; }

  // Process p sends some of its tokens to q.
  void transfer(int p, int q, int amount) {
    tokens_[p] -= amount;
    g_.set_value(p, tokens_[p]);
    send(p, q, amount);
  }

  // Process p records its own state, sends a marker on every outgoing channel and starts recording
  // every incoming channel except `via`, the one its first marker came down (-1 for the initiator).
  void record_state(int p, int via) {
    state_recorded_[p] = true;
    snapshot_.set(p, RECORDED, tokens_[p]);
    g_.mark_node(p, "done");
    for (const Channel& c : channels_) {
      if (c.u == p) send(p, c.v, MARKER);
    }
    for (std::size_t c = 0; c < channels_.size(); c++) {
      if (channels_[c].v == p && static_cast<int>(c) != via) {
        recording_[c] = true;
        snapshot_.set(n_ + static_cast<int>(c), RECORDED, 0);
        g_.mark_edge(channels_[c].u, channels_[c].v, "frontier");
      }
    }
  }

  // The oldest message on channel c arrives.
  void receive(int c) {
    const int u = channels_[c].u;
    const int v = channels_[c].v;
    const int message = queue_[c].front();
    queue_[c].pop_front();
    g_.inspect(u, v);
    show(c);
    if (message == MARKER) {
      if (!state_recorded_[v]) {
        t_.note(g_.label(v) + " gets its first marker, from " + g_.label(u) + ": it records its " +
                std::to_string(tokens_[v]) + " tokens, and the channel from " + g_.label(u) + " as empty");
        snapshot_.set(n_ + c, RECORDED, 0);
        finish_channel(c);
        record_state(v, c);
      } else {
        recording_[c] = false;
        finish_channel(c);
      }
      return;
    }
    tokens_[v] += message;
    g_.set_value(v, tokens_[v]);
    if (recording_[c]) {  // sent before u recorded its state, received after v recorded its own
      const int recorded = snapshot_.get(n_ + c, RECORDED);
      snapshot_.set(n_ + c, RECORDED, recorded + message);
      t_.note("This message of " + std::to_string(message) +
              " was in flight across the cut: it goes into the record of the channel from " + g_.label(u) + " to " +
              g_.label(v));
    }
  }

  // Deliver everything still in the channels, a message from each in turn, so every marker arrives.
  void drain() {
    while (any_in_flight()) {
      for (std::size_t c = 0; c < channels_.size(); c++) {
        if (!queue_[c].empty()) receive(static_cast<int>(c));
      }
    }
  }

 private:
  bool any_in_flight() const {
    for (const auto& q : queue_) {
      if (!q.empty()) return true;
    }
    return false;
  }

  // Label a channel with what is in it, the next message to arrive first; M is a marker.
  void show(int c) {
    const Channel& ch = channels_[c];
    if (queue_[c].empty()) {
      g_.clear_edge_label(ch.u, ch.v);
      return;
    }
    std::string text;
    for (int m : queue_[c]) {
      if (!text.empty()) text += " ";
      text += m == MARKER ? "M" : std::to_string(m);
    }
    g_.label_edge(ch.u, ch.v, text);
  }

  void send(int u, int v, int message) {
    const int c = channel(u, v);
    queue_[c].push_back(message);
    show(c);
  }

  void finish_channel(int c) {
    g_.mark_edge(channels_[c].u, channels_[c].v, "done");
    snapshot_.mark(n_ + c, RECORDED, "done");
  }

  TracedGraph& g_;
  Tracer& t_;
  int n_;
  std::vector<int> tokens_;
  std::vector<Channel> channels_;
  std::vector<std::deque<int>> queue_;  // oldest message first
  std::vector<bool> state_recorded_;
  std::vector<bool> recording_;
  TracedGrid snapshot_;
};

// Play the events, then drain the channels. An event is ["send", p, q, k] (p sends k tokens to q),
// ["receive", p, q] (the oldest message from p to q arrives) or ["snapshot", p] (p starts a snapshot).
void chandy_lamport(TracedGraph& g, Tracer& t, const std::vector<int>& tokens, const Json& events) {
  Snapshot s(g, t, tokens);
  for (const Json& event : events.as_array()) {
    const std::string kind = event[0].as_string();
    const int p = static_cast<int>(event[1].as_int());
    if (kind == "send") {
      s.transfer(p, static_cast<int>(event[2].as_int()), static_cast<int>(event[3].as_int()));
    } else if (kind == "receive") {
      s.receive(s.channel(p, static_cast<int>(event[2].as_int())));
    } else if (!s.state_recorded(p)) {
      t.note(g.label(p) + " starts a snapshot: it records its " + std::to_string(s.tokens(p)) +
             " tokens and sends a marker on each of its outgoing channels");
      s.record_state(p, -1);
    }
  }
  s.drain();
  int total = 0;
  for (int row = 0; row < s.table().rows(); row++) {
    total += s.table().get(row, RECORDED);
  }
  t.set("tokens in snapshot", total);
  t.note("The snapshot holds " + std::to_string(total) +
         " tokens, as many as the system has always had: no token is counted twice and none is missed");
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Recording");
  t.legend("done", "Recorded");
  TracedGraph g = t.graph("processes", input["graph"]);
  std::vector<int> tokens;
  for (const Json& k : input["tokens"].as_array()) tokens.push_back(static_cast<int>(k.as_int()));
  chandy_lamport(g, t, tokens, input["events"]);
}

ALGOVIZ_TOPIC("systems/chandy-lamport-snapshot", run)

}  // namespace
