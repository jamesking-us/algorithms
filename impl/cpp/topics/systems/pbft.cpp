// Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
// f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
// Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
// 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
// request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
// different requests at the same number. If the request is not executed in time, the replicas move to the
// next view with the next primary (a view change, simplified here).
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The columns of the log.
constexpr int PRE_PREPARE = 0, PREPARE_A = 1, PREPARE_B = 2, COMMIT_A = 3, COMMIT_B = 4, EXECUTED = 5,
              VIEW_CHANGES = 6;
const std::vector<std::string> kDigests = {"a", "b"};  // the two client requests waiting; a came first
const std::string kNone = "-";

using Counts = std::vector<std::array<int, 2>>;

int digest_index(const std::string& digest) { return digest == kDigests[0] ? 0 : 1; }

std::string join(const std::vector<std::string>& parts) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); i++) out += (i == 0 ? "" : ", ") + parts[i];
  return out;
}

std::vector<std::string> row_labels(const TracedGraph& g) {
  std::vector<std::string> out;
  for (int i = 0; i < g.size(); i++) out.push_back(g.label(i));
  return out;
}

class Replicas {
 public:
  // tells[i] is empty for an honest replica, else what faulty i sends each replica.
  Replicas(TracedGraph& g, Tracer& t, int f, const std::vector<std::optional<std::vector<std::string>>>& tells)
      : g_(g),
        t_(t),
        f_(f),
        n_(static_cast<int>(tells.size())),
        tells_(tells),
        log_(t.table("log", row_labels(g),
                     {"pre-prepare", "prepare a", "prepare b", "commit a", "commit b", "executed", "view changes"})),
        pre_prepared_(tells.size(), kNone),
        prepares_(tells.size(), {0, 0}),
        commits_(tells.size(), {0, 0}),
        prepared_(tells.size(), kNone),
        executed_(tells.size(), kNone) {
    for (int i = 0; i < n_; i++) {
      if (faulty(i)) g.mark_node(i, "pivot");
    }
  }

  int size() const { return n_; }
  bool faulty(int i) const { return tells_[static_cast<std::size_t>(i)].has_value(); }
  const std::string& executed(int i) const { return executed_[static_cast<std::size_t>(i)]; }

  // Pre-prepare, prepare and commit in one view, for sequence number 1.
  void run_view(int view, const std::string& request) {
    int primary = view % n_;
    t_.set("view", view);
    t_.set("primary", g_.label(primary));
    if (!faulty(primary)) g_.mark_node(primary, "active");
    // Pre-prepare: the primary proposes a request for sequence number 1.
    clear_links();
    if (!faulty(primary)) {
      pre_prepared_[static_cast<std::size_t>(primary)] = request;
      log_.set_text(primary, PRE_PREPARE, request);
    }
    for (int j = 0; j < n_; j++) {
      if (j == primary) continue;
      std::string said = faulty(primary) ? told(primary, j) : request;
      if (said == kNone) continue;
      send(primary, j, "pre-prepare " + said);
      if (!faulty(j)) {
        pre_prepared_[static_cast<std::size_t>(j)] = said;
        log_.set_text(j, PRE_PREPARE, said);
      }
    }
    // Prepare: every backup that has a pre-prepare tells all the others.
    clear_links();
    for (int i = 0; i < n_; i++) {
      if (i == primary) continue;
      if (faulty(i) || pre_prepared_[static_cast<std::size_t>(i)] != kNone) {
        multicast(i, "prepare", pre_prepared_[static_cast<std::size_t>(i)], prepares_, PREPARE_A);
      }
    }
    for (int j = 0; j < n_; j++) {
      std::size_t k = static_cast<std::size_t>(j);
      const std::string digest = pre_prepared_[k];
      if (!faulty(j) && digest != kNone && prepares_[k][static_cast<std::size_t>(digest_index(digest))] >= 2 * f_) {
        prepared_[k] = digest;
        g_.mark_node(j, "frontier");
      }
    }
    summarise(prepared_, "prepared", "the pre-prepare and 2f = " + std::to_string(2 * f_) + " matching prepares");
    // Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
    clear_links();
    for (int i = 0; i < n_; i++) {
      if (faulty(i) || prepared_[static_cast<std::size_t>(i)] != kNone) {
        multicast(i, "commit", prepared_[static_cast<std::size_t>(i)], commits_, COMMIT_A);
      }
    }
    for (int j = 0; j < n_; j++) {
      std::size_t k = static_cast<std::size_t>(j);
      const std::string digest = prepared_[k];
      if (!faulty(j) && digest != kNone && executed_[k] == kNone &&
          commits_[k][static_cast<std::size_t>(digest_index(digest))] >= 2 * f_ + 1) {
        executed_[k] = digest;
        log_.set_text(j, EXECUTED, digest);
        g_.mark_node(j, "done");
      }
    }
    summarise(executed_, "executed", "2f + 1 = " + std::to_string(2 * f_ + 1) + " matching commits");
  }

  // Every replica that executed replies to the client, which accepts a result once f + 1 replies
  // match. Return the result, or "-".
  std::string reply() {
    std::array<int, 2> votes = {0, 0};
    std::string result = kNone;
    for (int i = 0; i < n_; i++) {
      if (faulty(i) || executed(i) == kNone) continue;
      std::size_t d = static_cast<std::size_t>(digest_index(executed(i)));
      votes[d]++;
      t_.set("replies", "a: " + std::to_string(votes[0]) + ", b: " + std::to_string(votes[1]));
      if (votes[d] == f_ + 1 && result == kNone) {
        result = executed(i);
        t_.set("client accepts", result);
      }
    }
    return result;
  }

  // The honest replicas that have not executed ask the next primary to take over. With 2f + 1 such
  // messages it starts the next view and re-proposes a request any of them had prepared, or else the
  // oldest waiting request. Return that request, or "-" if the view change stalls.
  std::string view_change(int view) {
    clear_links();
    int primary = (view + 1) % n_;
    int votes = 0;
    std::string carried = kNone;
    for (int i = 0; i < n_; i++) {
      if (faulty(i) || executed(i) != kNone) continue;
      if (i != primary) send(i, primary, "view-change " + std::to_string(view + 1));
      if (carried == kNone) carried = prepared_[static_cast<std::size_t>(i)];
      if (!faulty(primary)) {
        votes++;
        log_.set(primary, VIEW_CHANGES, votes);
      }
    }
    if (faulty(primary)) {
      t_.note(g_.label(primary) + ", the next primary, is faulty and ignores the view change: it stalls");
      return kNone;
    }
    if (votes < 2 * f_ + 1) {
      t_.note("Only " + std::to_string(votes) + " view-change messages reach " + g_.label(primary) +
              ", fewer than 2f + 1 = " + std::to_string(2 * f_ + 1) + ": the view change stalls");
      return kNone;
    }
    std::string request = carried != kNone ? carried : kDigests[0];
    t_.note(g_.label(primary) + " has 2f + 1 = " + std::to_string(2 * f_ + 1) +
            " view-change messages: it becomes primary of view " + std::to_string(view + 1) + " and proposes " +
            request + " again");
    // Everything logged in the old view is dropped; the new view starts clean.
    for (int j = 0; j < n_; j++) {
      if (faulty(j)) continue;
      for (int column : {PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B}) log_.clear(j, column);
      std::size_t k = static_cast<std::size_t>(j);
      pre_prepared_[k] = kNone;
      prepares_[k] = {0, 0};
      commits_[k] = {0, 0};
      prepared_[k] = kNone;
      if (executed_[k] == kNone) g_.mark_node(j, "idle");
    }
    return request;
  }

 private:
  const std::string& told(int i, int j) const {
    return (*tells_[static_cast<std::size_t>(i)])[static_cast<std::size_t>(j)];
  }

  void send(int i, int j, const std::string& text) {
    g_.label_edge(i, j, text);
    for (const auto& link : labelled_) {
      if ((link.first == i && link.second == j) || (link.first == j && link.second == i)) return;
    }
    labelled_.emplace_back(i, j);
  }

  void clear_links() {
    for (const auto& link : labelled_) g_.clear_edge_label(link.first, link.second);
    labelled_.clear();
  }

  // Replica j logs one more message for the digest; return how many it now has.
  int count(Counts& counts, int column, int j, const std::string& digest) {
    int d = digest_index(digest);
    int& c = counts[static_cast<std::size_t>(j)][static_cast<std::size_t>(d)];
    c++;
    log_.set(j, column + d, c);
    return c;
  }

  // Replica i sends a prepare or commit to every other replica: an honest one sends the same digest to
  // all and logs its own, a faulty one sends whatever its script says.
  void multicast(int i, const std::string& kind, const std::string& digest, Counts& counts, int column) {
    if (!faulty(i)) count(counts, column, i, digest);
    for (int j = 0; j < n_; j++) {
      if (j == i) continue;
      std::string said = faulty(i) ? told(i, j) : digest;
      if (said == kNone) continue;
      send(i, j, kind + " " + said);
      if (!faulty(j)) count(counts, column, j, said);
    }
  }

  // Say which honest replicas reached a step, and with which request.
  void summarise(const std::vector<std::string>& outcome, const std::string& verb, const std::string& needs) {
    bool said = false;
    for (const std::string& digest : kDigests) {
      std::vector<std::string> names;
      for (int j = 0; j < n_; j++) {
        if (!faulty(j) && outcome[static_cast<std::size_t>(j)] == digest) names.push_back(g_.label(j));
      }
      if (!names.empty()) {
        t_.note(join(names) + " " + verb + " " + digest + ": " + (names.size() == 1 ? "it has " : "each has ") + needs);
        said = true;
      }
    }
    if (!said) t_.note("No honest replica has " + needs + " for one request: none has " + verb + " anything");
  }

  TracedGraph& g_;
  Tracer& t_;
  int f_;
  int n_;
  std::vector<std::optional<std::vector<std::string>>> tells_;
  TracedGrid log_;
  std::vector<std::string> pre_prepared_;
  Counts prepares_;
  Counts commits_;
  std::vector<std::string> prepared_;
  std::vector<std::string> executed_;
  std::vector<std::pair<int, int>> labelled_;  // links that carry a message label
};

// Order one request. Return what each replica executed ("-" for none, and for every faulty one).
std::vector<std::string> pbft(TracedGraph& g, Tracer& t, int f,
                              const std::vector<std::optional<std::vector<std::string>>>& tells) {
  Replicas replicas(g, t, f, tells);
  std::string request = kDigests[0];
  int view = 0;
  while (true) {
    replicas.run_view(view, request);
    replicas.reply();
    int honest = 0;
    int done = 0;
    for (int i = 0; i < replicas.size(); i++) {
      if (replicas.faulty(i)) continue;
      honest++;
      if (replicas.executed(i) != kNone) done++;
    }
    if (done == honest) break;
    if (view == replicas.size() - 1) {
      t.note("Every replica has had a turn as primary: give up");
      break;
    }
    t.note("Some honest replicas have not executed anything when their timers expire: they ask for view " +
           std::to_string(view + 1));
    request = replicas.view_change(view);
    if (request == kNone) break;
    view++;
  }
  std::vector<std::string> executed;
  bool saw_a = false;
  bool saw_b = false;
  for (int i = 0; i < replicas.size(); i++) {
    executed.push_back(replicas.executed(i));
    if (!replicas.faulty(i) && replicas.executed(i) == kDigests[0]) saw_a = true;
    if (!replicas.faulty(i) && replicas.executed(i) == kDigests[1]) saw_b = true;
  }
  if (saw_a && saw_b) {
    t.note(
        "Honest replicas executed different requests at the same sequence number: with more than f faulty replicas "
        "the quorums no longer overlap in an honest one");
  }
  return executed;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Primary");
  t.legend("frontier", "Prepared");
  t.legend("done", "Executed");
  t.legend("pivot", "Byzantine");
  TracedGraph g = t.graph("replicas", input["graph"]);
  std::vector<std::optional<std::vector<std::string>>> tells(static_cast<std::size_t>(g.size()));
  for (const Json& liar : input["faulty"].as_array()) {
    for (int i = 0; i < g.size(); i++) {
      if (g.label(i) != liar["replica"].as_string()) continue;
      std::vector<std::string> said;
      for (const Json& d : liar["tells"].as_array()) said.push_back(d.as_string());
      tells[static_cast<std::size_t>(i)] = said;
    }
  }
  pbft(g, t, static_cast<int>(input["f"].as_int()), tells);
}

ALGOVIZ_TOPIC("systems/pbft", run)

}  // namespace
