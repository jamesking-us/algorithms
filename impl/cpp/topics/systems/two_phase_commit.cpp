// Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
// every one abort. In the first phase it asks each to prepare; a participant that can commit writes
// "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
// coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
// to its own log, and tells everyone.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int COORDINATOR = 0;  // node 0 of the graph; the participants are nodes 1 .. n

std::string join(const std::vector<std::string>& names) {
  std::string out;
  for (std::size_t k = 0; k < names.size(); k++) {
    if (k > 0) out += ", ";
    out += names[k];
  }
  return out;
}

// Append a record to a log, which is forced to disk before anything else happens.
void write(TracedText& log, const std::string& record) { log.append(log.size() == 0 ? record : " " + record); }

// The coordinator crashes and restarts `downtime` ticks later. Return the time it restarts.
int coordinator_down(TracedGraph& g, const std::vector<std::string>& votes, int time, int downtime, Tracer& t) {
  g.mark_node(COORDINATOR, "pivot");
  std::vector<std::string> waiting;
  for (int p = 1; p < g.size(); p++) {
    if (votes[p - 1] == "yes") waiting.push_back(g.label(p));
  }
  if (!waiting.empty()) {
    t.note("The coordinator is down. " + join(waiting) +
           " voted yes, so they may neither commit nor abort on their own: they block, holding their locks");
  }
  time += downtime;
  t.set("time", time);
  g.mark_node(COORDINATOR, "active");
  return time;
}

// Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
// p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
// coordinator crashes: "none", "before-decision" or "after-decision"; it is down for `downtime` ticks.
std::string two_phase_commit(TracedGraph& g, const std::vector<std::string>& votes, int timeout,
                             const std::string& crash, int downtime, Tracer& t) {
  const int n = g.size() - 1;
  std::vector<TracedText> logs;
  for (int node = 0; node <= n; node++) logs.push_back(t.text(g.label(node) + " log", ""));
  int time = 0;
  t.set("time", time);

  // Phase 1: prepare. Every participant must say whether it can commit.
  write(logs[COORDINATOR], "prepare");
  g.mark_node(COORDINATOR, "active");
  for (int p = 1; p <= n; p++) {
    g.label_edge(COORDINATOR, p, "prepare");
  }
  time++;
  t.set("time", time);
  for (int p = 1; p <= n; p++) {
    const std::string& vote = votes[p - 1];
    if (vote == "silent") {
      g.mark_node(p, "pivot");  // crashed: the request is never answered
    } else if (vote == "yes") {
      write(logs[p], "prepared");  // promise to commit if told to, even after a crash
      g.mark_node(p, "frontier");
      g.label_edge(COORDINATOR, p, "yes");
    } else {
      write(logs[p], "abort");  // a no vote may abort at once
      g.mark_node(p, "rejected");
      g.label_edge(COORDINATOR, p, "no");
    }
  }

  time++;
  t.set("time", time);
  bool all_yes = true;
  for (int p = 1; p <= n; p++) {
    if (votes[p - 1] == "silent") {
      all_yes = false;
    } else {
      g.inspect(p, COORDINATOR);
      if (votes[p - 1] == "no") all_yes = false;
    }
  }
  std::vector<std::string> missing;
  for (int p = 1; p <= n; p++) {
    if (votes[p - 1] == "silent") missing.push_back(g.label(p));
  }
  if (!missing.empty()) {
    time += timeout - 1;
    t.set("time", time);
    t.note("No vote from " + join(missing) + " after " + std::to_string(timeout) +
           " ticks: the coordinator times out and aborts");
  }
  std::string decision = all_yes ? "commit" : "abort";

  // Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
  if (crash == "before-decision") {
    time = coordinator_down(g, votes, time, downtime, t);
    decision = "abort";  // nothing in the log: presume abort
    t.note("The coordinator's log has no decision, so it aborts: no one can have committed yet");
  }
  write(logs[COORDINATOR], decision);
  t.note("The coordinator logs " + decision + ": from now on the outcome is fixed, whatever fails");
  if (crash == "after-decision") {
    time = coordinator_down(g, votes, time, downtime, t);
    t.note("The coordinator's log says " + decision + ": it sends the decision again");
  }
  time++;
  t.set("time", time);
  for (int p = 1; p <= n; p++) {
    if (votes[p - 1] == "silent") continue;  // it will ask the coordinator when it restarts
    g.label_edge(COORDINATOR, p, decision);
    if (votes[p - 1] == "yes") {
      write(logs[p], decision);
      g.mark_node(p, decision == "commit" ? "done" : "rejected");
    }
  }

  time++;
  t.set("time", time);
  for (int p = 1; p <= n; p++) {
    if (votes[p - 1] != "silent") {
      g.label_edge(COORDINATOR, p, "ack");
      g.inspect(p, COORDINATOR);
    }
  }
  write(logs[COORDINATOR], "end");  // every live participant knows: the record can be forgotten
  g.mark_node(COORDINATOR, decision == "commit" ? "done" : "rejected");
  return decision;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Coordinating");
  t.legend("frontier", "Prepared");
  t.legend("done", "Committed");
  t.legend("rejected", "Aborted");
  t.legend("pivot", "Down");
  TracedGraph g = t.graph("network", input["graph"]);
  std::vector<std::string> votes;
  for (const Json& vote : input["votes"].as_array()) votes.push_back(vote.as_string());
  two_phase_commit(g, votes, static_cast<int>(input["timeout"].as_int()), input["crash"].as_string(),
                   static_cast<int>(input["downtime"].as_int()), t);
}

ALGOVIZ_TOPIC("systems/two-phase-commit", run)

}  // namespace
