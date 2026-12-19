// Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
// stored it, and a read answers once R of them have replied. Versions are numbered by the one client
// that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
// shares a replica with every write quorum, so a read sees the latest acknowledged write. After
// answering, the reader writes the newest copy back to any replica that replied with an older one (read
// repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
// is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int VERSION = 0, VALUE = 1, HINT = 2;  // the columns of the replicas table

struct Op {
  std::string op;  // "write", "read", "down" or "up"
  int value = 0;
  std::vector<int> replies;  // the nodes that answer, in the order they answer
  int node = -1;
};

// A target of a request: the node, and the replica it stands in for, or -1.
using Target = std::pair<int, int>;

// The replica a target stands in for, or -1 if it is on the preference list itself.
int owner_of(const std::vector<Target>& targets, int node) {
  for (const Target& target : targets) {
    if (target.first == node) return target.second;
  }
  return -1;
}

std::string join(const std::vector<std::string>& parts) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); i++) out += (i == 0 ? "" : ", ") + parts[i];
  return out;
}

std::vector<std::string> row_labels(const TracedGraph& g, int count) {
  std::vector<std::string> out;
  for (int i = 0; i < count; i++) out.push_back(g.label(i));
  return out;
}

class Cluster {
 public:
  Cluster(TracedGraph& g, Tracer& t, int n, int r, int w, int initial)
      : g_(g),
        t_(t),
        replicas_(g.size() - 1),  // nodes 0 .. replicas - 1 form the ring; the last node is the client
        client_(replicas_),
        n_(n),
        r_(r),
        w_(w),
        version_(replicas_, 0),  // 0: the node holds no copy of the key
        value_(replicas_, 0),
        hint_(replicas_, -1),  // the replica a stand-in holds its copy for, or -1
        down_(replicas_, false),
        shown_(replicas_, "idle"),
        table_(t.table("replicas", row_labels(g, replicas_), {"version", "value", "hint for"})) {
    t.set("N", n);
    t.set("R", r);
    t.set("W", w);
    for (int i = 0; i < n; i++) store(i, 1, initial);  // the key's preference list: the first N nodes on the ring
    acknowledged_ = 1;
    paint();
  }

  // Send the new version to every target; the ones in `replies` store it and acknowledge, in that
  // order. Return whether W acknowledgements came back.
  bool write(int value, const std::vector<int>& replies) {
    clear_links();
    writes_++;
    int version = writes_ + 1;
    t_.set("operation", "write " + std::to_string(value) + " as version " + std::to_string(version));
    std::vector<Target> targets = this->targets();
    for (const Target& target : targets) {
      send(target.first, "put #" + std::to_string(version));
      if (target.second >= 0) {
        const std::string& owner = g_.label(target.second);
        t_.note(owner + " is down: " + g_.label(target.first) + " takes its copy, with a hint that it belongs to " +
                owner);
      }
    }
    int acks = 0;
    for (int node : replies) {
      int owner = owner_of(targets, node);
      g_.inspect(client_, node);
      put(node, owner, version, value);
      send(node, "ack");
      acks++;
      if (acks == w_) {
        acknowledged_ = version;
        t_.set("acknowledged", version);
        t_.note("W = " + std::to_string(w_) + " acknowledged: the client is told the write succeeded");
      }
    }
    paint();
    std::vector<std::string> lost;
    for (const Target& target : targets) {
      if (std::find(replies.begin(), replies.end(), target.first) == replies.end()) lost.push_back(g_.label(target.first));
    }
    if (lost.size() == 1) {
      t_.note("The put to " + lost[0] + " is lost: it keeps the older version");
    } else if (!lost.empty()) {
      t_.note("The puts to " + join(lost) + " are lost: they keep the older version");
    }
    if (acks == 0) {
      t_.note("No acknowledgements of W = " + std::to_string(w_) + ": the write failed");
    } else if (acks < w_) {
      std::vector<std::string> kept;
      for (int node : replies) kept.push_back(g_.label(node));
      t_.note("Only " + std::to_string(acks) + " of W = " + std::to_string(w_) +
              " acknowledged: the client is told the write failed, yet version " + std::to_string(version) +
              " stays on " + join(kept) + " and nothing removes it");
    }
    return acks >= w_;
  }

  // Ask every target; answer with the newest of the first R replies, then repair every replica that
  // replied with an older version. Return the value read, or -1 if fewer than R replied.
  int read(const std::vector<int>& replies) {
    clear_links();
    t_.set("operation", "read");
    std::vector<Target> targets = this->targets();
    for (const Target& target : targets) send(target.first, "get");
    int answer = -1;
    int best = -1;
    for (int k = 0; k < static_cast<int>(replies.size()); k++) {
      int node = replies[static_cast<std::size_t>(k)];
      g_.inspect(node, client_);
      int version = table_.get(node, VERSION);
      int value = table_.get(node, VALUE);
      send(node, version > 0 ? "#" + std::to_string(version) + " = " + std::to_string(value) : "no copy");
      if (k < r_ && version > best) {
        best = version;
        answer = value;
      }
      if (k == r_ - 1) {
        t_.set("read", answer);
        std::string said = "Replies from R = " + std::to_string(r_) + ": the newest is version " +
                           std::to_string(best) + ", so the read returns " + std::to_string(answer);
        if (best < acknowledged_) {
          t_.note(said + ", a stale value, though version " + std::to_string(acknowledged_) + " was acknowledged");
        } else {
          t_.note(said);
        }
      }
    }
    if (static_cast<int>(replies.size()) < r_) {
      t_.note("Only " + std::to_string(replies.size()) + " of R = " + std::to_string(r_) + " replied: the read fails");
      return -1;
    }
    int newest = 0;
    for (int node : replies) newest = std::max(newest, version_[static_cast<std::size_t>(node)]);
    int source = -1;
    for (int node : replies) {
      if (source < 0 && version_[static_cast<std::size_t>(node)] == newest) source = node;
    }
    for (int node : replies) {
      if (version_[static_cast<std::size_t>(node)] < newest) {
        int owner = owner_of(targets, node);
        put(node, owner, newest, value_[static_cast<std::size_t>(source)]);
        send(node, "repair #" + std::to_string(newest));
        t_.note("Read repair: " + g_.label(node) + " answered with an older version, so it is sent version " +
                std::to_string(newest));
      }
    }
    paint();
    return answer;
  }

  void fail(int node) {
    clear_links();
    down_[static_cast<std::size_t>(node)] = true;
    t_.set("operation", g_.label(node) + " goes down");
    paint();
  }

  // The node comes back; every stand-in holding a copy for it hands the copy over and drops it.
  void recover(int node) {
    clear_links();
    down_[static_cast<std::size_t>(node)] = false;
    t_.set("operation", g_.label(node) + " comes back");
    for (int holder = 0; holder < replicas_; holder++) {
      std::size_t h = static_cast<std::size_t>(holder);
      if (hint_[h] != node) continue;
      bool linked = false;
      for (const Edge& e : g_.edges()) {
        if ((e.u == holder && e.v == node) || (e.u == node && e.v == holder)) linked = true;
      }
      if (!linked) g_.add_edge(holder, node);
      g_.label_edge(holder, node, "handoff #" + std::to_string(version_[h]));
      if (version_[h] > version_[static_cast<std::size_t>(node)]) store(node, version_[h], value_[h]);
      t_.note("Hinted handoff: " + g_.label(holder) + " gives " + g_.label(node) +
              " the copy it kept for it, then deletes its own");
      hint_[h] = -1;
      version_[h] = 0;
      value_[h] = 0;
      table_.clear(holder, VERSION);
      table_.clear(holder, VALUE);
      table_.clear(holder, HINT);
      if (linked) {
        g_.clear_edge_label(holder, node);
      } else {
        g_.remove_edge(holder, node);
      }
    }
    paint();
  }

 private:
  void store(int node, int version, int value) {
    version_[static_cast<std::size_t>(node)] = version;
    value_[static_cast<std::size_t>(node)] = value;
    table_.set(node, VERSION, version);
    table_.set(node, VALUE, value);
  }

  // Store a version on a node unless it has a newer one; a stand-in also records whose copy it is.
  void put(int node, int owner, int version, int value) {
    std::size_t i = static_cast<std::size_t>(node);
    if (version > version_[i]) store(node, version, value);
    if (owner >= 0 && hint_[i] != owner) {
      hint_[i] = owner;
      table_.set_text(node, HINT, g_.label(owner));
    }
  }

  // Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing.
  void paint() {
    int newest = *std::max_element(version_.begin(), version_.end());
    for (int i = 0; i < replicas_; i++) {
      std::size_t k = static_cast<std::size_t>(i);
      std::string state;
      if (down_[k]) {
        state = "pivot";
      } else if (hint_[k] >= 0) {
        state = "frontier";
      } else if (version_[k] == 0) {
        state = "idle";
      } else if (version_[k] == newest) {
        state = "done";
      } else {
        state = "rejected";
      }
      if (state != shown_[k]) {
        g_.mark_node(i, state);
        shown_[k] = state;
      }
    }
  }

  void send(int node, const std::string& text) {
    g_.label_edge(client_, node, text);
    if (std::find(labelled_.begin(), labelled_.end(), node) == labelled_.end()) labelled_.push_back(node);
  }

  void clear_links() {
    for (int node : labelled_) g_.clear_edge_label(client_, node);
    labelled_.clear();
  }

  // The first N nodes that are up, walking the ring from the key's home. A node beyond the preference
  // list stands in for the first replica of the list that is down.
  std::vector<Target> targets() const {
    std::vector<int> missing;
    for (int i = 0; i < n_; i++) {
      if (down_[static_cast<std::size_t>(i)]) missing.push_back(i);
    }
    std::vector<Target> chosen;
    std::size_t next_missing = 0;
    for (int i = 0; i < replicas_; i++) {
      if (static_cast<int>(chosen.size()) == n_) break;
      if (down_[static_cast<std::size_t>(i)]) continue;
      if (i < n_) {
        chosen.emplace_back(i, -1);
      } else {
        chosen.emplace_back(i, missing[next_missing++]);
      }
    }
    return chosen;
  }

  TracedGraph& g_;
  Tracer& t_;
  int replicas_;
  int client_;
  int n_, r_, w_;
  std::vector<int> version_;
  std::vector<int> value_;
  std::vector<int> hint_;
  std::vector<bool> down_;
  std::vector<std::string> shown_;  // the mark each node shows
  std::vector<int> labelled_;       // replicas whose link to the client carries a label
  int writes_ = 0;                  // the client numbers its writes: version 1 is the initial value
  int acknowledged_ = 0;            // the version of the latest write that reached W replicas
  TracedGrid table_;
};

// Apply the operations in order. Replies name nodes by number.
void replicate(TracedGraph& g, Tracer& t, int n, int r, int w, int initial, const std::vector<Op>& ops) {
  Cluster cluster(g, t, n, r, w, initial);
  for (const Op& op : ops) {
    if (op.op == "write") {
      cluster.write(op.value, op.replies);
    } else if (op.op == "read") {
      cluster.read(op.replies);
    } else if (op.op == "down") {
      cluster.fail(op.node);
    } else {
      cluster.recover(op.node);
    }
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Up to date");
  t.legend("rejected", "Stale");
  t.legend("frontier", "Holds a hint");
  t.legend("pivot", "Down");
  TracedGraph g = t.graph("ring", input["graph"]);
  auto index_of = [&g](const std::string& name) {
    for (int i = 0; i < g.size(); i++) {
      if (g.label(i) == name) return i;
    }
    return -1;
  };
  std::vector<Op> ops;
  for (const Json& item : input["ops"].as_array()) {
    Op op;
    op.op = item["op"].as_string();
    if (op.op == "write" || op.op == "read") {
      for (const Json& name : item["replies"].as_array()) op.replies.push_back(index_of(name.as_string()));
      if (item.contains("value")) op.value = static_cast<int>(item["value"].as_int());
    } else {
      op.node = index_of(item["node"].as_string());
    }
    ops.push_back(op);
  }
  replicate(g, t, static_cast<int>(input["n"].as_int()), static_cast<int>(input["r"].as_int()),
            static_cast<int>(input["w"].as_int()), static_cast<int>(input["initial"].as_int()), ops);
}

ALGOVIZ_TOPIC("systems/quorum-replication", run)

}  // namespace
