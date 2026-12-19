// Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
// events, stamps the whole vector on every message, and on receiving a message takes the larger of
// each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
// exactly whether one happened before the other or the two are concurrent.
#include "algoviz/topic.h"

// An event: "local" at a process, "send" from a process to `other`, or "receive" of message `other`.
typedef struct {
  const char *kind;
  int process;
  int other;
} Event;

// Events are named a, b, c, ... in the order they happen.
static const char *name(int k) { return av_format("%c", (char)('a' + k)); }

static bool is(const Event *event, const char *kind) { return strcmp(event->kind, kind) == 0; }

// Run the events in order and return the table of each event's vector. Messages are numbered from
// 0 in the order they were sent. Time runs to the right on the timeline; each process is a line,
// the first at the top.
static AvGrid *vector_clocks(const char **processes, int p, const Event *events, int n, AvPlane *timeline,
                             AvTracer *t) {
  AvStrs message_names = {0};
  for (int k = 0; k < n; k++) {
    if (is(&events[k], "send")) {
      const char *label =
          av_format("m%d %s to %s", message_names.len + 1, processes[events[k].process], processes[events[k].other]);
      av_push(&message_names, label);
    }
  }
  const char **event_names = AV_NEW(const char *, n > 0 ? n : 1);
  for (int k = 0; k < n; k++) event_names[k] = av_format("%s at %s", name(k), processes[events[k].process]);
  AvGrid *clocks = av_table(t, "clocks", processes, p, processes, p);  // row q is process q's vector
  const char **message_rows = message_names.len > 0 ? message_names.items : event_names;
  AvGrid *messages = av_table(t, "messages", message_rows, message_names.len, processes, p);
  AvGrid *vectors = av_table(t, "vectors", event_names, n, processes, p);
  for (int q = 0; q < p; q++) {
    for (int r = 0; r < p; r++) {
      av_grid_set(clocks, q, r, 0);
    }
    av_plane_add_labelled(timeline, 0, p - q, processes[q], "diamond");
    av_plane_extend(timeline, processes[q], 0, p - q);
  }

  AvInts sent_by = {0};  // the event that sent each message
  for (int k = 0; k < n; k++) {
    const Event *event = &events[k];
    const int q = event->process;
    if (is(event, "receive")) {
      const int m = event->other;
      for (int r = 0; r < p; r++) {
        const int stamp = av_grid_get(messages, m, r);
        const int own = av_grid_get(clocks, q, r);
        if (stamp > own) {
          av_grid_set(clocks, q, r, stamp);  // learn what the sender knew
        }
      }
      for (int r = 0; r < p; r++) {
        av_grid_mark(messages, m, r, "done");
      }
    }
    const int own = av_grid_get(clocks, q, q);
    av_grid_set(clocks, q, q, own + 1);  // every event ticks the process's own entry
    for (int r = 0; r < p; r++) {
      av_grid_set(vectors, k, r, av_grid_value(clocks, q, r));
    }
    av_plane_extend(timeline, processes[q], k + 1, p - q);
    av_plane_add_labelled(timeline, k + 1, p - q, name(k), "dot");
    if (is(event, "send")) {
      const int m = sent_by.len;
      av_push(&sent_by, k);
      for (int r = 0; r < p; r++) {
        av_grid_set(messages, m, r, av_grid_value(clocks, q, r));  // the message carries the whole vector
      }
      for (int r = 0; r < p; r++) {
        av_grid_mark(messages, m, r, "frontier");
      }
    } else if (is(event, "receive")) {
      const int m = event->other;
      const int sender = events[sent_by.items[m]].process;
      const double xy[] = {(double)(sent_by.items[m] + 1), (double)(p - sender), (double)(k + 1), (double)(p - q)};
      av_plane_path(timeline, av_format("m%d", m + 1), xy, 2, false, "path");
    }
  }
  for (int q = 0; q < p; q++) {
    av_plane_extend(timeline, processes[q], n + 1, p - q);
  }
  return vectors;
}

// Compare the vectors of events a and b entry by entry. Return -1 if a happened before b, 1 if b
// happened before a, and 0 if they are concurrent (or the same event).
static int compare(AvGrid *vectors, AvPlane *timeline, int p, int a, int b, AvTracer *t) {
  const int pair[] = {p + a, p + b};
  av_plane_mark_all(timeline, pair, 2, "active");
  int smaller = 0;  // entries where a's vector is smaller
  int larger = 0;   // entries where a's vector is larger
  for (int r = 0; r < p; r++) {
    const int va = av_grid_get(vectors, a, r);
    const int vb = av_grid_get(vectors, b, r);
    av_grid_mark(vectors, b, r, "active");
    if (va < vb) {
      smaller++;
      av_grid_mark(vectors, a, r, "target");
    } else if (va > vb) {
      larger++;
      av_grid_mark(vectors, a, r, "rejected");
    } else {
      av_grid_mark(vectors, a, r, "pivot");
    }
  }
  int result;
  if (smaller > 0 && larger == 0) {
    av_notef(t, "No entry of %s is larger and at least one is smaller: %s happened before %s", name(a), name(a),
             name(b));
    result = -1;
  } else if (larger > 0 && smaller == 0) {
    av_notef(t, "No entry of %s is smaller and at least one is larger: %s happened before %s", name(a), name(b),
             name(a));
    result = 1;
  } else {
    av_notef(t, "%s is smaller in one entry and larger in another: %s and %s are concurrent", name(a), name(a),
             name(b));
    result = 0;
  }
  for (int r = 0; r < p; r++) {
    av_grid_mark(vectors, a, r, "idle");
    av_grid_mark(vectors, b, r, "idle");
  }
  av_plane_mark_all(timeline, pair, 2, "idle");
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "In flight");
  av_legend(t, "done", "Delivered");
  av_legend(t, "path", "Message");
  av_legend(t, "active", "Compared");
  av_legend(t, "target", "Smaller");
  av_legend(t, "rejected", "Larger");
  av_legend(t, "pivot", "Equal");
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
  AvGrid *vectors = vector_clocks(processes, p, events, n, timeline, t);
  const AvJson *queries = av_get(input, "queries");
  for (int k = 0; k < av_len(queries); k++) {
    const AvJson *query = av_at(queries, k);
    compare(vectors, timeline, p, (int)av_at_int(query, 0), (int)av_at_int(query, 1), t);
  }
}

ALGOVIZ_TOPIC("systems/vector-clocks", run);
