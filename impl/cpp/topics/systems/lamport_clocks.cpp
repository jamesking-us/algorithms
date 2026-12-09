// Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
// the counter on every message it sends, and on receiving a message sets the counter past both its
// own value and the stamp. If one event happened before another, its clock is smaller; the converse
// does not hold, and the queries at the end show why.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int CLOCK = 0;  // the column of the clocks table
constexpr int STAMP = 0;  // the column of the messages table

// An event: "local" at a process, "send" from a process to `other`, or "receive" of message `other`.
struct Event {
  std::string kind;
  int process;
  int other;
};

// Events are named a, b, c, ... in the order they happen.
std::string name(int k) { return std::string(1, static_cast<char>('a' + k)); }

// Run the events in order and return the clock value of each. Messages are numbered from 0 in
// the order they were sent. Time runs to the right on the timeline; each process is a line, the
// first at the top. Point q is the name of process q, and point p + k is event k.
std::vector<int> lamport(const std::vector<std::string>& processes, const std::vector<Event>& events,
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
  TracedGrid clocks = t.table("clocks", processes, {"clock"});
  TracedGrid messages = t.table("messages", message_names, {"stamp"});
  for (int q = 0; q < p; q++) {
    clocks.set(q, CLOCK, 0);
    timeline.add(0, p - q, processes[q], "diamond");
    timeline.extend(processes[q], 0, p - q);
  }

  std::vector<int> clock_of(static_cast<std::size_t>(n), 0);
  std::vector<int> sent_by;  // the event that sent each message
  for (int k = 0; k < n; k++) {
    const std::string& kind = events[k].kind;
    const int q = events[k].process;
    int clock;
    if (kind == "receive") {
      const int m = events[k].other;
      const int stamp = messages.get(m, STAMP);
      const int local = clocks.get(q, CLOCK);
      clock = std::max(local, stamp) + 1;  // jump past everything the sender had seen
    } else {
      clock = clocks.get(q, CLOCK) + 1;  // a local event or a send: just tick
    }
    clocks.set(q, CLOCK, clock);
    clock_of[k] = clock;
    timeline.extend(processes[q], k + 1, p - q);
    timeline.add(k + 1, p - q, name(k) + ":" + std::to_string(clock));
    if (kind == "send") {
      const int m = static_cast<int>(sent_by.size());
      sent_by.push_back(k);
      messages.set(m, STAMP, clock);  // the message carries the sender's clock
      messages.mark(m, STAMP, "frontier");
    } else if (kind == "receive") {
      const int m = events[k].other;
      const int sender = events[sent_by[m]].process;
      timeline.path("m" + std::to_string(m + 1),
                    {{static_cast<double>(sent_by[m] + 1), static_cast<double>(p - sender)},
                     {static_cast<double>(k + 1), static_cast<double>(p - q)}},
                    false, "path");
      messages.mark(m, STAMP, "done");
    }
  }
  for (int q = 0; q < p; q++) {
    timeline.extend(processes[q], n + 1, p - q);
  }
  return clock_of;
}

// The events that happened before event k, in order: those reached by walking back along each
// process's line and from every receive to its send.
std::vector<int> happened_before(int p, const std::vector<Event>& events, int k) {
  const int n = static_cast<int>(events.size());
  std::vector<int> sent_by;
  std::vector<int> previous(static_cast<std::size_t>(n), -1);  // the event before on the same process
  std::vector<int> last(static_cast<std::size_t>(p), -1);
  for (int e = 0; e < n; e++) {
    if (events[e].kind == "send") sent_by.push_back(e);
    previous[e] = last[events[e].process];
    last[events[e].process] = e;
  }
  std::vector<bool> seen(static_cast<std::size_t>(n), false);
  std::vector<int> stack = {k};
  while (!stack.empty()) {
    const int e = stack.back();
    stack.pop_back();
    std::vector<int> before = {previous[e]};
    if (events[e].kind == "receive") before.push_back(sent_by[events[e].other]);
    for (int b : before) {
      if (b >= 0 && !seen[b]) {
        seen[b] = true;
        stack.push_back(b);
      }
    }
  }
  std::vector<int> past;
  for (int e = 0; e < n; e++) {
    if (seen[e]) past.push_back(e);
  }
  return past;
}

// Show everything that happened before event b, then say whether event a (earlier in the run) is
// among it. Return whether a happened before b.
bool compare(TracedPlane& timeline, int p, const std::vector<Event>& events, const std::vector<int>& clock_of, int a,
             int b, Tracer& t) {
  const std::vector<int> past = happened_before(p, events, b);
  if (!past.empty()) {
    std::vector<int> points;
    for (int e : past) points.push_back(p + e);
    timeline.mark_all(points, "visited");
  }
  timeline.mark(p + b, "target");
  timeline.mark(p + a, "pivot");
  const bool before = std::find(past.begin(), past.end(), a) != past.end();
  const std::string ca = std::to_string(clock_of[a]);
  const std::string cb = std::to_string(clock_of[b]);
  if (before) {
    t.note(name(a) + " happened before " + name(b) + ", so its clock is smaller: " + ca + " < " + cb);
  } else if (clock_of[a] < clock_of[b]) {
    t.note(name(a) + " and " + name(b) + " are concurrent: no chain of messages joins them, yet " + ca + " < " + cb +
           ". A smaller clock does not mean happened before");
  } else {
    t.note(name(a) + " and " + name(b) + " are concurrent, and " + ca + " >= " + cb + " alone proves that " + name(a) +
           " did not happen before " + name(b));
  }
  std::vector<int> shown = past;
  shown.push_back(b);
  if (!before) shown.push_back(a);
  std::sort(shown.begin(), shown.end());
  std::vector<int> points;
  for (int e : shown) points.push_back(p + e);
  timeline.mark_all(points, "idle");
  return before;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "In flight");
  t.legend("done", "Delivered");
  t.legend("path", "Message");
  t.legend("visited", "Happened before");
  t.legend("pivot", "First event");
  t.legend("target", "Second event");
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
  const std::vector<int> clock_of = lamport(processes, events, timeline, t);
  for (const Json& query : input["queries"].as_array()) {
    compare(timeline, p, events, clock_of, static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()), t);
  }
}

ALGOVIZ_TOPIC("systems/lamport-clocks", run)

}  // namespace
