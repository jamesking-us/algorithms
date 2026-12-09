// Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
// events, stamps the whole vector on every message, and on receiving a message takes the larger of
// each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
// exactly whether one happened before the other or the two are concurrent.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An event: "local" at a process, "send" from a process to `other`, or "receive" of message `other`.
struct Event {
  std::string kind;
  int process;
  int other;
};

// Events are named a, b, c, ... in the order they happen.
std::string name(int k) { return std::string(1, static_cast<char>('a' + k)); }

// Run the events in order and return the table of each event's vector. Messages are numbered from
// 0 in the order they were sent. Time runs to the right on the timeline; each process is a line,
// the first at the top.
TracedGrid vector_clocks(const std::vector<std::string>& processes, const std::vector<Event>& events,
                         TracedPlane& timeline, Tracer& t) {
  const int p = static_cast<int>(processes.size());
  const int n = static_cast<int>(events.size());
  std::vector<std::string> message_names;
  for (const Event& event : events) {
    if (event.kind == "send") {
      message_names.push_back("m" + std::to_string(message_names.size() + 1) + " " + processes[event.process] + " to " +
                              processes[event.other]);
    }
  }
  std::vector<std::string> event_names;
  for (int k = 0; k < n; k++) event_names.push_back(name(k) + " at " + processes[events[k].process]);
  TracedGrid clocks = t.table("clocks", processes, processes);  // row q is process q's vector
  TracedGrid messages = t.table("messages", message_names, processes);
  TracedGrid vectors = t.table("vectors", event_names, processes);
  for (int q = 0; q < p; q++) {
    for (int r = 0; r < p; r++) {
      clocks.set(q, r, 0);
    }
    timeline.add(0, p - q, processes[q], "diamond");
    timeline.extend(processes[q], 0, p - q);
  }

  std::vector<int> sent_by;  // the event that sent each message
  for (int k = 0; k < n; k++) {
    const std::string& kind = events[k].kind;
    const int q = events[k].process;
    if (kind == "receive") {
      const int m = events[k].other;
      for (int r = 0; r < p; r++) {
        const int stamp = messages.get(m, r);
        const int own = clocks.get(q, r);
        if (stamp > own) {
          clocks.set(q, r, stamp);  // learn what the sender knew
        }
      }
      for (int r = 0; r < p; r++) {
        messages.mark(m, r, "done");
      }
    }
    const int own = clocks.get(q, q);
    clocks.set(q, q, own + 1);  // every event ticks the process's own entry
    for (int r = 0; r < p; r++) {
      vectors.set(k, r, clocks.value(q, r));
    }
    timeline.extend(processes[q], k + 1, p - q);
    timeline.add(k + 1, p - q, name(k));
    if (kind == "send") {
      const int m = static_cast<int>(sent_by.size());
      sent_by.push_back(k);
      for (int r = 0; r < p; r++) {
        messages.set(m, r, clocks.value(q, r));  // the message carries the whole vector
      }
      for (int r = 0; r < p; r++) {
        messages.mark(m, r, "frontier");
      }
    } else if (kind == "receive") {
      const int m = events[k].other;
      const int sender = events[sent_by[m]].process;
      timeline.path("m" + std::to_string(m + 1),
                    {{static_cast<double>(sent_by[m] + 1), static_cast<double>(p - sender)},
                     {static_cast<double>(k + 1), static_cast<double>(p - q)}},
                    false, "path");
    }
  }
  for (int q = 0; q < p; q++) {
    timeline.extend(processes[q], n + 1, p - q);
  }
  return vectors;
}

// Compare the vectors of events a and b entry by entry. Return -1 if a happened before b, 1 if b
// happened before a, and 0 if they are concurrent (or the same event).
int compare(TracedGrid& vectors, TracedPlane& timeline, int p, int a, int b, Tracer& t) {
  timeline.mark_all({p + a, p + b}, "active");
  int smaller = 0;  // entries where a's vector is smaller
  int larger = 0;   // entries where a's vector is larger
  for (int r = 0; r < p; r++) {
    const int va = vectors.get(a, r);
    const int vb = vectors.get(b, r);
    vectors.mark(b, r, "active");
    if (va < vb) {
      smaller++;
      vectors.mark(a, r, "target");
    } else if (va > vb) {
      larger++;
      vectors.mark(a, r, "rejected");
    } else {
      vectors.mark(a, r, "pivot");
    }
  }
  int result;
  if (smaller > 0 && larger == 0) {
    t.note("No entry of " + name(a) + " is larger and at least one is smaller: " + name(a) + " happened before " + name(b));
    result = -1;
  } else if (larger > 0 && smaller == 0) {
    t.note("No entry of " + name(a) + " is smaller and at least one is larger: " + name(b) + " happened before " + name(a));
    result = 1;
  } else {
    t.note(name(a) + " is smaller in one entry and larger in another: " + name(a) + " and " + name(b) +
           " are concurrent");
    result = 0;
  }
  for (int r = 0; r < p; r++) {
    vectors.mark(a, r, "idle");
    vectors.mark(b, r, "idle");
  }
  timeline.mark_all({p + a, p + b}, "idle");
  return result;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "In flight");
  t.legend("done", "Delivered");
  t.legend("path", "Message");
  t.legend("active", "Compared");
  t.legend("target", "Smaller");
  t.legend("rejected", "Larger");
  t.legend("pivot", "Equal");
  std::vector<std::string> processes;
  for (const Json& process : input["processes"].as_array()) processes.push_back(process.as_string());
  std::vector<Event> events;
  for (const Json& event : input["events"].as_array()) {
    const int other = event.size() > 2 ? static_cast<int>(event[2].as_int()) : -1;
    events.push_back({event[0].as_string(), static_cast<int>(event[1].as_int()), other});
  }
  const int p = static_cast<int>(processes.size());
  TracedPlane timeline = t.plane("timeline", Json(Json::Object{{"x_min", 0},
                                                              {"x_max", static_cast<int>(events.size()) + 1},
                                                              {"y_min", 0},
                                                              {"y_max", p + 1},
                                                              {"x_label", "time"}}));
  TracedGrid vectors = vector_clocks(processes, events, timeline, t);
  for (const Json& query : input["queries"].as_array()) {
    compare(vectors, timeline, p, static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()), t);
  }
}

ALGOVIZ_TOPIC("systems/vector-clocks", run)

}  // namespace
