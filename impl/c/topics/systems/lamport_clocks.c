// Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
// the counter on every message it sends, and on receiving a message sets the counter past both its
// own value and the stamp. If one event happened before another, its clock is smaller; the converse
// does not hold, and the queries at the end show why.
#include "algoviz/topic.h"

enum { CLOCK = 0 };  // the column of the clocks table
enum { STAMP = 0 };  // the column of the messages table

// An event: "local" at a process, "send" from a process to `other`, or "receive" of message `other`.
typedef struct {
  const char *kind;
  int process;
  int other;
} Event;

// Events are named a, b, c, ... in the order they happen.
static const char *name(int k) { return av_format("%c", (char)('a' + k)); }

static bool is(const Event *event, const char *kind) { return strcmp(event->kind, kind) == 0; }

// Run the events in order and return the clock value of each. Messages are numbered from 0 in
// the order they were sent. Time runs to the right on the timeline; each process is a line, the
// first at the top. Point q is the name of process q, and point p + k is event k.
static int *lamport(const char **processes, int p, const Event *events, int n, AvPlane *timeline, AvTracer *t) {
  AvStrs message_names = {0};
  for (int k = 0; k < n; k++) {
    if (is(&events[k], "send")) {
      const char *label =
          av_format("m%d %s to %s", message_names.len + 1, processes[events[k].process], processes[events[k].other]);
      av_push(&message_names, label);
    }
  }
  const char *clock_column[] = {"clock"};
  AvGrid *clocks = av_table(t, "clocks", processes, p, clock_column, 1);
  const char *stamp_column[] = {"stamp"};
  const char **message_rows = message_names.len > 0 ? message_names.items : (const char *[]){""};
  AvGrid *messages = av_table(t, "messages", message_rows, message_names.len, stamp_column, 1);
  for (int q = 0; q < p; q++) {
    av_grid_set(clocks, q, CLOCK, 0);
    av_plane_add_labelled(timeline, 0, p - q, processes[q], "diamond");
    av_plane_extend(timeline, processes[q], 0, p - q);
  }

  int *clock_of = AV_NEW(int, n);
  AvInts sent_by = {0};  // the event that sent each message
  for (int k = 0; k < n; k++) {
    const Event *event = &events[k];
    const int q = event->process;
    int clock;
    if (is(event, "receive")) {
      const int m = event->other;
      const int stamp = av_grid_get(messages, m, STAMP);
      const int local = av_grid_get(clocks, q, CLOCK);
      clock = (local < stamp ? stamp : local) + 1;  // jump past everything the sender had seen
    } else {
      clock = av_grid_get(clocks, q, CLOCK) + 1;  // a local event or a send: just tick
    }
    av_grid_set(clocks, q, CLOCK, clock);
    clock_of[k] = clock;
    av_plane_extend(timeline, processes[q], k + 1, p - q);
    av_plane_add_labelled(timeline, k + 1, p - q, av_format("%s:%d", name(k), clock), "dot");
    if (is(event, "send")) {
      const int m = sent_by.len;
      av_push(&sent_by, k);
      av_grid_set(messages, m, STAMP, clock);  // the message carries the sender's clock
      av_grid_mark(messages, m, STAMP, "frontier");
    } else if (is(event, "receive")) {
      const int m = event->other;
      const int sender = events[sent_by.items[m]].process;
      const double xy[] = {(double)(sent_by.items[m] + 1), (double)(p - sender), (double)(k + 1), (double)(p - q)};
      av_plane_path(timeline, av_format("m%d", m + 1), xy, 2, false, "path");
      av_grid_mark(messages, m, STAMP, "done");
    }
  }
  for (int q = 0; q < p; q++) {
    av_plane_extend(timeline, processes[q], n + 1, p - q);
  }
  return clock_of;
}

// The events that happened before event k, in order: those reached by walking back along each
// process's line and from every receive to its send.
static AvInts happened_before(int p, const Event *events, int n, int k) {
  AvInts sent_by = {0};
  int *previous = AV_NEW(int, n);  // the event before on the same process
  int *last = AV_NEW(int, p);
  for (int q = 0; q < p; q++) last[q] = -1;
  for (int e = 0; e < n; e++) {
    if (is(&events[e], "send")) av_push(&sent_by, e);
    previous[e] = last[events[e].process];
    last[events[e].process] = e;
  }
  bool *seen = AV_NEW(bool, n);
  AvInts stack = {0};
  av_push(&stack, k);
  while (stack.len > 0) {
    const int e = av_pop(&stack);
    AvInts before = {0};
    av_push(&before, previous[e]);
    if (is(&events[e], "receive")) av_push(&before, sent_by.items[events[e].other]);
    for (int i = 0; i < before.len; i++) {
      const int b = before.items[i];
      if (b >= 0 && !seen[b]) {
        seen[b] = true;
        av_push(&stack, b);
      }
    }
  }
  AvInts past = {0};
  for (int e = 0; e < n; e++) {
    if (seen[e]) av_push(&past, e);
  }
  return past;
}

static int compare_ints(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return (x > y) - (x < y);
}

// Show everything that happened before event b, then say whether event a (earlier in the run) is
// among it. Return whether a happened before b.
static bool compare(AvPlane *timeline, int p, const Event *events, int n, const int *clock_of, int a, int b,
                    AvTracer *t) {
  const AvInts past = happened_before(p, events, n, b);
  if (past.len > 0) {
    AvInts points = {0};
    for (int i = 0; i < past.len; i++) av_push(&points, p + past.items[i]);
    av_plane_mark_all(timeline, points.items, points.len, "visited");
  }
  av_plane_mark(timeline, p + b, "target");
  av_plane_mark(timeline, p + a, "pivot");
  const bool before = av_ints_contains(&past, a);
  const int ca = clock_of[a];
  const int cb = clock_of[b];
  if (before) {
    av_notef(t, "%s happened before %s, so its clock is smaller: %d < %d", name(a), name(b), ca, cb);
  } else if (clock_of[a] < clock_of[b]) {
    av_notef(t,
             "%s and %s are concurrent: no chain of messages joins them, yet %d < %d. A smaller clock does not mean "
             "happened before",
             name(a), name(b), ca, cb);
  } else {
    av_notef(t, "%s and %s are concurrent, and %d >= %d alone proves that %s did not happen before %s", name(a),
             name(b), ca, cb, name(a), name(b));
  }
  AvInts shown = av_ints_copy(&past);
  av_push(&shown, b);
  if (!before) av_push(&shown, a);
  av_sort(shown.items, shown.len, sizeof shown.items[0], compare_ints);
  AvInts points = {0};
  for (int i = 0; i < shown.len; i++) av_push(&points, p + shown.items[i]);
  av_plane_mark_all(timeline, points.items, points.len, "idle");
  return before;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "In flight");
  av_legend(t, "done", "Delivered");
  av_legend(t, "path", "Message");
  av_legend(t, "visited", "Happened before");
  av_legend(t, "pivot", "First event");
  av_legend(t, "target", "Second event");
  const AvJson *process_list = av_get(input, "processes");
  const char **processes = av_as_strs(process_list);
  const int p = av_len(process_list);
  const AvJson *event_list = av_get(input, "events");
  const int n = av_len(event_list);
  Event *events = AV_NEW(Event, n);
  for (int k = 0; k < n; k++) {
    const AvJson *event = av_at(event_list, k);
    const int other = av_len(event) > 2 ? (int)av_at_int(event, 2) : -1;
    events[k] = (Event){av_at_str(event, 0), (int)av_at_int(event, 1), other};
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(n + 1));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(p + 1));
  av_json_put(spec, "x_label", av_str("time"));
  AvPlane *timeline = av_plane(t, "timeline", spec);
  const int *clock_of = lamport(processes, p, events, n, timeline, t);
  const AvJson *queries = av_get(input, "queries");
  for (int k = 0; k < av_len(queries); k++) {
    const AvJson *query = av_at(queries, k);
    compare(timeline, p, events, n, clock_of, (int)av_at_int(query, 0), (int)av_at_int(query, 1), t);
  }
}

ALGOVIZ_TOPIC("systems/lamport-clocks", run);
