// Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
// every one abort. In the first phase it asks each to prepare; a participant that can commit writes
// "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
// coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
// to its own log, and tells everyone.
#include "algoviz/topic.h"

enum { COORDINATOR = 0 };  // node 0 of the graph; the participants are nodes 1 .. n

static const char *join(const AvStrs *names) {
  const char *out = "";
  for (int k = 0; k < names->len; k++) {
    out = av_format("%s%s%s", out, k > 0 ? ", " : "", names->items[k]);
  }
  return out;
}

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// Append a record to a log, which is forced to disk before anything else happens.
static void write_record(AvText *log, const char *record) {
  av_text_append(log, av_text_size(log) == 0 ? record : av_format(" %s", record));
}

// The coordinator crashes and restarts `downtime` ticks later. Return the time it restarts.
static int coordinator_down(AvGraph *g, const char **votes, int time, int downtime, AvTracer *t) {
  av_graph_mark_node(g, COORDINATOR, "pivot");
  AvStrs waiting = {0};
  for (int p = 1; p < av_graph_size(g); p++) {
    if (is(votes[p - 1], "yes")) av_push(&waiting, av_graph_label(g, p));
  }
  if (waiting.len > 0) {
    av_notef(t,
             "The coordinator is down. %s voted yes, so they may neither commit nor abort on their own: they block, "
             "holding their locks",
             join(&waiting));
  }
  time += downtime;
  av_set(t, "time", av_int(time));
  av_graph_mark_node(g, COORDINATOR, "active");
  return time;
}

// Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
// p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
// coordinator crashes: "none", "before-decision" or "after-decision"; it is down for `downtime` ticks.
static const char *two_phase_commit(AvGraph *g, const char **votes, int timeout, const char *crash, int downtime,
                                    AvTracer *t) {
  const int n = av_graph_size(g) - 1;
  AvText **logs = AV_NEW(AvText *, n + 1);
  for (int node = 0; node <= n; node++) logs[node] = av_text(t, av_format("%s log", av_graph_label(g, node)), "");
  int time = 0;
  av_set(t, "time", av_int(time));

  // Phase 1: prepare. Every participant must say whether it can commit.
  write_record(logs[COORDINATOR], "prepare");
  av_graph_mark_node(g, COORDINATOR, "active");
  for (int p = 1; p <= n; p++) {
    av_graph_label_edge(g, COORDINATOR, p, "prepare");
  }
  time++;
  av_set(t, "time", av_int(time));
  for (int p = 1; p <= n; p++) {
    const char *vote = votes[p - 1];
    if (is(vote, "silent")) {
      av_graph_mark_node(g, p, "pivot");  // crashed: the request is never answered
    } else if (is(vote, "yes")) {
      write_record(logs[p], "prepared");  // promise to commit if told to, even after a crash
      av_graph_mark_node(g, p, "frontier");
      av_graph_label_edge(g, COORDINATOR, p, "yes");
    } else {
      write_record(logs[p], "abort");  // a no vote may abort at once
      av_graph_mark_node(g, p, "rejected");
      av_graph_label_edge(g, COORDINATOR, p, "no");
    }
  }

  time++;
  av_set(t, "time", av_int(time));
  bool all_yes = true;
  for (int p = 1; p <= n; p++) {
    if (is(votes[p - 1], "silent")) {
      all_yes = false;
    } else {
      av_graph_inspect(g, p, COORDINATOR);
      if (is(votes[p - 1], "no")) all_yes = false;
    }
  }
  AvStrs missing = {0};
  for (int p = 1; p <= n; p++) {
    if (is(votes[p - 1], "silent")) av_push(&missing, av_graph_label(g, p));
  }
  if (missing.len > 0) {
    time += timeout - 1;
    av_set(t, "time", av_int(time));
    av_notef(t, "No vote from %s after %d ticks: the coordinator times out and aborts", join(&missing), timeout);
  }
  const char *decision = all_yes ? "commit" : "abort";

  // Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
  if (is(crash, "before-decision")) {
    time = coordinator_down(g, votes, time, downtime, t);
    decision = "abort";  // nothing in the log: presume abort
    av_note(t, "The coordinator's log has no decision, so it aborts: no one can have committed yet");
  }
  write_record(logs[COORDINATOR], decision);
  av_notef(t, "The coordinator logs %s: from now on the outcome is fixed, whatever fails", decision);
  if (is(crash, "after-decision")) {
    time = coordinator_down(g, votes, time, downtime, t);
    av_notef(t, "The coordinator's log says %s: it sends the decision again", decision);
  }
  time++;
  av_set(t, "time", av_int(time));
  for (int p = 1; p <= n; p++) {
    if (is(votes[p - 1], "silent")) continue;  // it will ask the coordinator when it restarts
    av_graph_label_edge(g, COORDINATOR, p, decision);
    if (is(votes[p - 1], "yes")) {
      write_record(logs[p], decision);
      av_graph_mark_node(g, p, is(decision, "commit") ? "done" : "rejected");
    }
  }

  time++;
  av_set(t, "time", av_int(time));
  for (int p = 1; p <= n; p++) {
    if (!is(votes[p - 1], "silent")) {
      av_graph_label_edge(g, COORDINATOR, p, "ack");
      av_graph_inspect(g, p, COORDINATOR);
    }
  }
  write_record(logs[COORDINATOR], "end");  // every live participant knows: the record can be forgotten
  av_graph_mark_node(g, COORDINATOR, is(decision, "commit") ? "done" : "rejected");
  return decision;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Coordinating");
  av_legend(t, "frontier", "Prepared");
  av_legend(t, "done", "Committed");
  av_legend(t, "rejected", "Aborted");
  av_legend(t, "pivot", "Down");
  AvGraph *g = av_graph(t, "network", av_get(input, "graph"), NULL);
  const char **votes = av_as_strs(av_get(input, "votes"));
  two_phase_commit(g, votes, (int)av_get_int(input, "timeout"), av_get_str(input, "crash"),
                   (int)av_get_int(input, "downtime"), t);
}

ALGOVIZ_TOPIC("systems/two-phase-commit", run);
