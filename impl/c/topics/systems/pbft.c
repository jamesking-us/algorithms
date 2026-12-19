// Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
// f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
// Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
// 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
// request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
// different requests at the same number. If the request is not executed in time, the replicas move to the
// next view with the next primary (a view change, simplified here).
#include <stdbool.h>
#include <string.h>

#include "algoviz/topic.h"

// The columns of the log.
enum { PRE_PREPARE = 0, PREPARE_A = 1, PREPARE_B = 2, COMMIT_A = 3, COMMIT_B = 4, EXECUTED = 5, VIEW_CHANGES = 6 };
static const char *const kDigests[] = {"a", "b"};  // the two client requests waiting; a came first
static const char *const kNone = "-";

typedef int Counts[2];

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

static int digest_index(const char *digest) { return is(digest, kDigests[0]) ? 0 : 1; }

static const char *join(const AvStrs *parts) {
  const char *out = "";
  for (int i = 0; i < parts->len; i++) out = av_format("%s%s%s", out, i == 0 ? "" : ", ", parts->items[i]);
  return out;
}

static const char **row_labels(const AvGraph *g) {
  const int n = av_graph_size(g);
  const char **out = AV_NEW(const char *, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) out[i] = av_graph_label(g, i);
  return out;
}

// What a faulty replica sends each replica.
typedef struct {
  bool faulty;
  const char **said;
  int count;
} Tell;

typedef struct {
  int first;
  int second;
} Link;

typedef struct {
  AvGraph *g;
  AvTracer *t;
  int f;
  int n;
  const Tell *tells;
  AvGrid *log;
  const char **pre_prepared;
  Counts *prepares;
  Counts *commits;
  const char **prepared;
  const char **executed;
  AV_VEC(Link) labelled;  // links that carry a message label
} Replicas;

static bool faulty(const Replicas *r, int i) { return r->tells[i].faulty; }
static const char *executed_of(const Replicas *r, int i) { return r->executed[i]; }

static const char *told(const Replicas *r, int i, int j) {
  if (j >= r->tells[i].count) av_fail("faulty replica %d says nothing to replica %d", i, j);
  return r->tells[i].said[j];
}

// tells[i].faulty is false for an honest replica, else tells[i].said is what faulty i sends each replica.
static Replicas *new_replicas(AvGraph *g, AvTracer *t, int f, const Tell *tells, int n) {
  Replicas *r = AV_NEW(Replicas, 1);
  r->g = g;
  r->t = t;
  r->f = f;
  r->n = n;
  r->tells = tells;
  static const char *const cols[] = {"pre-prepare", "prepare a", "prepare b", "commit a",
                                     "commit b",    "executed",  "view changes"};
  r->log = av_table(t, "log", row_labels(g), av_graph_size(g), cols, 7);
  const int size = n > 0 ? n : 1;
  r->pre_prepared = AV_NEW(const char *, size);
  r->prepares = AV_NEW(Counts, size);
  r->commits = AV_NEW(Counts, size);
  r->prepared = AV_NEW(const char *, size);
  r->executed = AV_NEW(const char *, size);
  for (int i = 0; i < n; i++) {
    r->pre_prepared[i] = kNone;
    r->prepared[i] = kNone;
    r->executed[i] = kNone;
  }
  for (int i = 0; i < n; i++) {
    if (faulty(r, i)) av_graph_mark_node(g, i, "pivot");
  }
  return r;
}

static void send_message(Replicas *r, int i, int j, const char *text) {
  av_graph_label_edge(r->g, i, j, text);
  for (int k = 0; k < r->labelled.len; k++) {
    const Link link = r->labelled.items[k];
    if ((link.first == i && link.second == j) || (link.first == j && link.second == i)) return;
  }
  av_push(&r->labelled, ((Link){i, j}));
}

static void clear_links(Replicas *r) {
  for (int k = 0; k < r->labelled.len; k++) {
    av_graph_label_edge(r->g, r->labelled.items[k].first, r->labelled.items[k].second, NULL);
  }
  r->labelled.len = 0;
}

// Replica j logs one more message for the digest; return how many it now has.
static int count(Replicas *r, Counts *counts, int column, int j, const char *digest) {
  const int d = digest_index(digest);
  int *c = &counts[j][d];
  (*c)++;
  av_grid_set(r->log, j, column + d, *c);
  return *c;
}

// Replica i sends a prepare or commit to every other replica: an honest one sends the same digest to
// all and logs its own, a faulty one sends whatever its script says.
static void multicast(Replicas *r, int i, const char *kind, const char *digest, Counts *counts, int column) {
  if (!faulty(r, i)) count(r, counts, column, i, digest);
  for (int j = 0; j < r->n; j++) {
    if (j == i) continue;
    const char *said = faulty(r, i) ? told(r, i, j) : digest;
    if (is(said, kNone)) continue;
    send_message(r, i, j, av_format("%s %s", kind, said));
    if (!faulty(r, j)) count(r, counts, column, j, said);
  }
}

// Say which honest replicas reached a step, and with which request.
static void summarise(Replicas *r, const char **outcome, const char *verb, const char *needs) {
  bool said = false;
  for (int d = 0; d < 2; d++) {
    const char *digest = kDigests[d];
    AvStrs names = {0};
    for (int j = 0; j < r->n; j++) {
      if (!faulty(r, j) && is(outcome[j], digest)) av_push(&names, av_graph_label(r->g, j));
    }
    if (names.len > 0) {
      av_notef(r->t, "%s %s %s: %s%s", join(&names), verb, digest, names.len == 1 ? "it has " : "each has ", needs);
      said = true;
    }
  }
  if (!said) av_notef(r->t, "No honest replica has %s for one request: none has %s anything", needs, verb);
}

// Pre-prepare, prepare and commit in one view, for sequence number 1.
static void run_view(Replicas *r, int view, const char *request) {
  const int primary = view % r->n;
  av_set(r->t, "view", av_int(view));
  av_set(r->t, "primary", av_str(av_graph_label(r->g, primary)));
  if (!faulty(r, primary)) av_graph_mark_node(r->g, primary, "active");
  // Pre-prepare: the primary proposes a request for sequence number 1.
  clear_links(r);
  if (!faulty(r, primary)) {
    r->pre_prepared[primary] = request;
    av_grid_set_text(r->log, primary, PRE_PREPARE, request);
  }
  for (int j = 0; j < r->n; j++) {
    if (j == primary) continue;
    const char *said = faulty(r, primary) ? told(r, primary, j) : request;
    if (is(said, kNone)) continue;
    send_message(r, primary, j, av_format("pre-prepare %s", said));
    if (!faulty(r, j)) {
      r->pre_prepared[j] = said;
      av_grid_set_text(r->log, j, PRE_PREPARE, said);
    }
  }
  // Prepare: every backup that has a pre-prepare tells all the others.
  clear_links(r);
  for (int i = 0; i < r->n; i++) {
    if (i == primary) continue;
    if (faulty(r, i) || !is(r->pre_prepared[i], kNone)) {
      multicast(r, i, "prepare", r->pre_prepared[i], r->prepares, PREPARE_A);
    }
  }
  for (int j = 0; j < r->n; j++) {
    const char *digest = r->pre_prepared[j];
    if (!faulty(r, j) && !is(digest, kNone) && r->prepares[j][digest_index(digest)] >= 2 * r->f) {
      r->prepared[j] = digest;
      av_graph_mark_node(r->g, j, "frontier");
    }
  }
  summarise(r, r->prepared, "prepared", av_format("the pre-prepare and 2f = %d matching prepares", 2 * r->f));
  // Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
  clear_links(r);
  for (int i = 0; i < r->n; i++) {
    if (faulty(r, i) || !is(r->prepared[i], kNone)) {
      multicast(r, i, "commit", r->prepared[i], r->commits, COMMIT_A);
    }
  }
  for (int j = 0; j < r->n; j++) {
    const char *digest = r->prepared[j];
    if (!faulty(r, j) && !is(digest, kNone) && is(r->executed[j], kNone) &&
        r->commits[j][digest_index(digest)] >= 2 * r->f + 1) {
      r->executed[j] = digest;
      av_grid_set_text(r->log, j, EXECUTED, digest);
      av_graph_mark_node(r->g, j, "done");
    }
  }
  summarise(r, r->executed, "executed", av_format("2f + 1 = %d matching commits", 2 * r->f + 1));
}

// Every replica that executed replies to the client, which accepts a result once f + 1 replies
// match. Return the result, or "-".
static const char *reply(Replicas *r) {
  int votes[2] = {0, 0};
  const char *result = kNone;
  for (int i = 0; i < r->n; i++) {
    if (faulty(r, i) || is(executed_of(r, i), kNone)) continue;
    const int d = digest_index(executed_of(r, i));
    votes[d]++;
    av_set(r->t, "replies", av_str(av_format("a: %d, b: %d", votes[0], votes[1])));
    if (votes[d] == r->f + 1 && is(result, kNone)) {
      result = executed_of(r, i);
      av_set(r->t, "client accepts", av_str(result));
    }
  }
  return result;
}

// The honest replicas that have not executed ask the next primary to take over. With 2f + 1 such
// messages it starts the next view and re-proposes a request any of them had prepared, or else the
// oldest waiting request. Return that request, or "-" if the view change stalls.
static const char *view_change(Replicas *r, int view) {
  clear_links(r);
  const int primary = (view + 1) % r->n;
  int votes = 0;
  const char *carried = kNone;
  for (int i = 0; i < r->n; i++) {
    if (faulty(r, i) || !is(executed_of(r, i), kNone)) continue;
    if (i != primary) send_message(r, i, primary, av_format("view-change %d", view + 1));
    if (is(carried, kNone)) carried = r->prepared[i];
    if (!faulty(r, primary)) {
      votes++;
      av_grid_set(r->log, primary, VIEW_CHANGES, votes);
    }
  }
  if (faulty(r, primary)) {
    av_notef(r->t, "%s, the next primary, is faulty and ignores the view change: it stalls",
             av_graph_label(r->g, primary));
    return kNone;
  }
  if (votes < 2 * r->f + 1) {
    av_notef(r->t, "Only %d view-change messages reach %s, fewer than 2f + 1 = %d: the view change stalls", votes,
             av_graph_label(r->g, primary), 2 * r->f + 1);
    return kNone;
  }
  const char *request = !is(carried, kNone) ? carried : kDigests[0];
  av_notef(r->t, "%s has 2f + 1 = %d view-change messages: it becomes primary of view %d and proposes %s again",
           av_graph_label(r->g, primary), 2 * r->f + 1, view + 1, request);
  // Everything logged in the old view is dropped; the new view starts clean.
  static const int columns[] = {PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B};
  for (int j = 0; j < r->n; j++) {
    if (faulty(r, j)) continue;
    for (int c = 0; c < 5; c++) av_grid_clear(r->log, j, columns[c]);
    r->pre_prepared[j] = kNone;
    r->prepares[j][0] = 0;
    r->prepares[j][1] = 0;
    r->commits[j][0] = 0;
    r->commits[j][1] = 0;
    r->prepared[j] = kNone;
    if (is(r->executed[j], kNone)) av_graph_mark_node(r->g, j, "idle");
  }
  return request;
}

// Order one request. Return what each replica executed ("-" for none, and for every faulty one).
static const char **pbft(AvGraph *g, AvTracer *t, int f, const Tell *tells, int n) {
  Replicas *replicas = new_replicas(g, t, f, tells, n);
  const char *request = kDigests[0];
  int view = 0;
  while (true) {
    run_view(replicas, view, request);
    reply(replicas);
    int honest = 0;
    int done = 0;
    for (int i = 0; i < replicas->n; i++) {
      if (faulty(replicas, i)) continue;
      honest++;
      if (!is(executed_of(replicas, i), kNone)) done++;
    }
    if (done == honest) break;
    if (view == replicas->n - 1) {
      av_note(t, "Every replica has had a turn as primary: give up");
      break;
    }
    av_notef(t, "Some honest replicas have not executed anything when their timers expire: they ask for view %d",
             view + 1);
    request = view_change(replicas, view);
    if (is(request, kNone)) break;
    view++;
  }
  const char **executed = AV_NEW(const char *, n > 0 ? n : 1);
  bool saw_a = false;
  bool saw_b = false;
  for (int i = 0; i < replicas->n; i++) {
    executed[i] = executed_of(replicas, i);
    if (!faulty(replicas, i) && is(executed_of(replicas, i), kDigests[0])) saw_a = true;
    if (!faulty(replicas, i) && is(executed_of(replicas, i), kDigests[1])) saw_b = true;
  }
  if (saw_a && saw_b) {
    av_note(t,
            "Honest replicas executed different requests at the same sequence number: with more than f faulty replicas "
            "the quorums no longer overlap in an honest one");
  }
  return executed;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Primary");
  av_legend(t, "frontier", "Prepared");
  av_legend(t, "done", "Executed");
  av_legend(t, "pivot", "Byzantine");
  AvGraph *g = av_graph(t, "replicas", av_get(input, "graph"), NULL);
  const int n = av_graph_size(g);
  Tell *tells = AV_NEW(Tell, n > 0 ? n : 1);
  const AvJson *liars = av_get(input, "faulty");
  for (int k = 0; k < av_len(liars); k++) {
    const AvJson *liar = av_at(liars, k);
    for (int i = 0; i < n; i++) {
      if (!is(av_graph_label(g, i), av_get_str(liar, "replica"))) continue;
      const AvJson *said = av_get(liar, "tells");
      tells[i] = (Tell){true, av_as_strs(said), av_len(said)};
    }
  }
  pbft(g, t, (int)av_get_int(input, "f"), tells, n);
}

ALGOVIZ_TOPIC("systems/pbft", run);
