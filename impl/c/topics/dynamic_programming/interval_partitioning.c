// Interval partitioning: put every lecture in a room using as few rooms as possible.
#include "algoviz/topic.h"

enum { FROM = 0, TO = 1, ROOM = 2 };  // the columns of the table

// Lectures are named A, B, C, ... in input order.
static const char *name(int k) { return av_format("%c", (char)('A' + k)); }

typedef struct {
  int index;
  int start;
} Lecture;

// Earliest start first; ties stay in input order (av_sort is stable).
static int by_start(const void *a, const void *b) {
  const Lecture *x = a;
  const Lecture *y = b;
  return (x->start > y->start) - (x->start < y->start);
}

// Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
// Return the room of each lecture in input order.
//
// There is at least one lecture, and every lecture finishes after it starts. A room is free
// again at the moment its lecture finishes.
static int *partition(const int *starts, const int *finishes, int n, AvTracer *t) {
  Lecture *sorted = AV_NEW(Lecture, n);
  for (int k = 0; k < n; k++) sorted[k] = (Lecture){k, starts[k]};
  av_sort(sorted, n, sizeof sorted[0], by_start);
  int *order = AV_NEW(int, n);
  const char **names = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    order[k] = sorted[k].index;
    names[k] = name(order[k]);
  }
  AvGrid *lectures = av_table(t, "lectures", names, n, ((const char *[]){"from", "to", "room"}), 3);
  // The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
  // one to a line, in table order; a lecture moves up to the line of its room when it gets one.
  // Room r is line r from the top, and no more rooms are open than lectures have been placed,
  // so the rooms never reach a lecture that is still waiting.
  int last = finishes[0];
  for (int k = 1; k < n; k++) {
    if (finishes[k] > last) last = finishes[k];
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(last));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(n + 1));
  av_json_put(spec, "x_label", av_str("time"));
  AvPlane *timetable = av_plane(t, "timetable", spec);
  for (int row = 0; row < n; row++) {
    const int k = order[row];
    av_grid_set(lectures, row, FROM, starts[k]);
    av_grid_set(lectures, row, TO, finishes[k]);
    const double line = n - row;
    av_plane_add_labelled(timetable, starts[k], line, name(k), "dot");  // point number `row`
    av_plane_path(timetable, name(k), ((double[]){starts[k], line, finishes[k], line}), 2, false, NULL);
  }
  AvPriorityQueue *rooms = av_priority_queue(t, "rooms", NULL);  // each room in use, by the time it becomes free

  int *room_of = AV_NEW(int, n);
  int opened = 0;
  for (int row = 0; row < n; row++) {
    const int start = av_grid_get(lectures, row, FROM);
    const int finish = av_grid_get(lectures, row, TO);
    int room;
    if (!av_priority_queue_empty(rooms) && av_priority_queue_min_priority(rooms) <= start) {
      room = av_priority_queue_pop(rooms);  // the room that is free soonest is free already
    } else {
      opened++;  // every room is busy at this start time: open another
      room = opened;
      av_set(t, "rooms", av_int(opened));
    }
    av_priority_queue_push(rooms, room, finish);
    av_grid_set(lectures, row, ROOM, room);
    room_of[order[row]] = room;
    const double line = n + 1 - room;
    av_plane_move(timetable, row, start, line);
    av_plane_group(timetable, row, room - 1);
    av_plane_path(timetable, name(order[row]), ((double[]){start, line, finish, line}), 2, false, "path");
  }
  return room_of;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *starts = av_get(input, "starts");
  partition(av_as_ints(starts), av_as_ints(av_get(input, "finishes")), av_len(starts), t);
}

ALGOVIZ_TOPIC("dynamic-programming/interval-partitioning", run);
