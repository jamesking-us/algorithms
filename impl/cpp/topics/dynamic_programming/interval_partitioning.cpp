// Interval partitioning: put every lecture in a room using as few rooms as possible.
#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int FROM = 0, TO = 1, ROOM = 2;  // the columns of the table

// Lectures are named A, B, C, ... in input order.
std::string name(int k) { return std::string(1, static_cast<char>('A' + k)); }

// Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
// Return the room of each lecture in input order.
//
// There is at least one lecture, and every lecture finishes after it starts. A room is free
// again at the moment its lecture finishes.
std::vector<int> partition(const std::vector<int>& starts, const std::vector<int>& finishes, Tracer& t) {
  const int n = static_cast<int>(starts.size());
  std::vector<int> order(n);
  std::iota(order.begin(), order.end(), 0);
  // Earliest start first; ties stay in input order.
  std::stable_sort(order.begin(), order.end(), [&](int i, int j) { return starts[i] < starts[j]; });
  std::vector<std::string> names;
  for (int k : order) {
    names.push_back(name(k));
  }
  TracedGrid lectures = t.table("lectures", names, {"from", "to", "room"});
  // The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
  // one to a line, in table order; a lecture moves up to the line of its room when it gets one.
  // Room r is line r from the top, and no more rooms are open than lectures have been placed,
  // so the rooms never reach a lecture that is still waiting.
  const int last = *std::max_element(finishes.begin(), finishes.end());
  TracedPlane timetable = t.plane(
      "timetable", Json(Json::Object{{"x_min", 0}, {"x_max", last}, {"y_min", 0}, {"y_max", n + 1}, {"x_label", "time"}}));
  for (int row = 0; row < n; row++) {
    const int k = order[row];
    lectures.set(row, FROM, starts[k]);
    lectures.set(row, TO, finishes[k]);
    const double line = n - row;
    timetable.add(starts[k], line, name(k));  // point number `row`
    timetable.path(name(k), {{static_cast<double>(starts[k]), line}, {static_cast<double>(finishes[k]), line}});
  }
  TracedPriorityQueue rooms = t.priority_queue("rooms");  // each room in use, by the time it becomes free

  std::vector<int> room_of(n, 0);
  int opened = 0;
  for (int row = 0; row < n; row++) {
    const int start = lectures.get(row, FROM);
    const int finish = lectures.get(row, TO);
    int room;
    if (!rooms.empty() && rooms.min_priority() <= start) {
      room = rooms.pop();  // the room that is free soonest is free already
    } else {
      opened++;  // every room is busy at this start time: open another
      room = opened;
      t.set("rooms", opened);
    }
    rooms.push(room, finish);
    lectures.set(row, ROOM, room);
    room_of[order[row]] = room;
    const double line = n + 1 - room;
    timetable.move(row, start, line);
    timetable.group(row, room - 1);
    timetable.path(name(order[row]), {{static_cast<double>(start), line}, {static_cast<double>(finish), line}}, false,
                   "path");
  }
  return room_of;
}

void run(const Json& input, Tracer& t) {
  partition(input["starts"].as_int_vector(), input["finishes"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/interval-partitioning", run)

}  // namespace
