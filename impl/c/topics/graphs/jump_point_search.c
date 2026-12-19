// Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same.
#include <stdlib.h>

#include "algoviz/topic.h"

enum { STRAIGHT = 10, DIAGONAL = 14 };  // the cost of one step: 14 is close to 10·√2

typedef struct {
  int dr;
  int dc;
} Step;

// The four straight steps, then the diagonals.
static const Step COMPASS[8] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}};

static int sign(int x) { return (x > 0) - (x < 0); }
static int max_int(int a, int b) { return a > b ? a : b; }
static int min_int(int a, int b) { return a < b ? a : b; }

static const char *compass_name(int dr, int dc) {
  static const char *const rows[3] = {"north", "", "south"};
  static const char *const cols[3] = {"west", "", "east"};
  const char *vertical = rows[dr + 1];
  const char *horizontal = cols[dc + 1];
  return av_format("%s%s%s", vertical, vertical[0] != '\0' && horizontal[0] != '\0' ? "-" : "", horizontal);
}

// The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after.
static int octile(const AvGrid *grid, int a, int b) {
  int rows = abs(av_grid_row(grid, a) - av_grid_row(grid, b));
  int cols = abs(av_grid_col(grid, a) - av_grid_col(grid, b));
  return STRAIGHT * max_int(rows, cols) + (DIAGONAL - STRAIGHT) * min_int(rows, cols);
}

static bool is_open(const AvGrid *grid, int r, int c) {
  return 0 <= r && r < av_grid_rows(grid) && 0 <= c && c < av_grid_cols(grid) && !av_grid_is_wall(grid, r, c);
}

// Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
// both cells it passes between must be open.
static bool can_step(const AvGrid *grid, int r, int c, int dr, int dc) {
  return is_open(grid, r + dr, c + dc) && is_open(grid, r + dr, c) && is_open(grid, r, c + dc);
}

// After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be
// reached through here? It must if it is open and the cell behind it is a wall: then nothing could step
// to it diagonally from the cell we came from.
static bool forced(const AvGrid *grid, int r, int c, int dr, int dc, int side) {
  int beside_r = r + side * dc, beside_c = c + side * dr;
  return is_open(grid, beside_r, beside_c) && !is_open(grid, beside_r - dr, beside_c - dc);
}

// One search on one grid, with the cells it has shown so far.
typedef struct {
  AvGrid *grid;
  AvTracer *t;
  int goal;
  bool *shown;        // cells that already have a colour: scanned, queued or the goal
  int scanned;        // how many cells the scans have passed over
  int expanded;       // how many cells have been taken off the queue and expanded
  bool explained[2];  // whether a straight and a diagonal jump point have been explained yet
} JumpPointSearch;

// Show that a scan went through a cell without stopping: it never enters the queue from this direction.
static void pass_over(JumpPointSearch *s, int cell) {
  if (!s->shown[cell]) {
    s->shown[cell] = true;
    s->scanned += 1;
    av_grid_mark_cell(s->grid, cell, "visited");
  }
}

// Scan from (r, c) in direction (dr, dc) and return the first jump point, or -1 if the scan ends at a wall.
// A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from which a straight
// scan finds one of those.
static int jump(JumpPointSearch *s, int r, int c, int dr, int dc) {
  while (can_step(s->grid, r, c, dr, dc)) {
    r += dr;
    c += dc;
    int cell = av_grid_cell(s->grid, r, c);
    if (cell == s->goal) {
      return cell;
    }
    if (dr == 0 || dc == 0) {
      if (forced(s->grid, r, c, dr, dc, 1) || forced(s->grid, r, c, dr, dc, -1)) {
        return cell;
      }
    } else if (jump(s, r, c, dr, 0) != -1) {
      return cell;
    } else if (jump(s, r, c, 0, dc) != -1) {
      return cell;
    }
    pass_over(s, cell);
  }
  return -1;
}

// The directions worth scanning from a cell, given the jump point it was reached from. Every other
// direction leads to cells that are reached at least as cheaply without passing through this cell.
static int directions(const JumpPointSearch *s, int cell, int parent, Step result[8]) {
  if (parent == -1) {
    for (int k = 0; k < 8; k++) result[k] = COMPASS[k];
    return 8;
  }
  const AvGrid *grid = s->grid;
  int r = av_grid_row(grid, cell), c = av_grid_col(grid, cell);
  int dr = sign(r - av_grid_row(grid, parent));
  int dc = sign(c - av_grid_col(grid, parent));
  if (dr != 0 && dc != 0) {
    result[0] = (Step){dr, 0};
    result[1] = (Step){0, dc};
    result[2] = (Step){dr, dc};
    return 3;
  }
  int count = 0;
  result[count++] = (Step){dr, dc};
  static const int sides[2] = {1, -1};
  for (int k = 0; k < 2; k++) {
    int side = sides[k];
    if (forced(grid, r, c, dr, dc, side)) {
      result[count++] = (Step){side * dc, side * dr};
      result[count++] = (Step){dr + side * dc, dc + side * dr};
    }
  }
  return count;
}

// Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does.
static void explain(JumpPointSearch *s, int v, int dr, int dc) {
  int kind = dr == 0 || dc == 0 ? 0 : 1;
  if (v == s->goal || s->explained[kind]) {
    return;
  }
  s->explained[kind] = true;
  const char *where = av_format("(%d, %d)", av_grid_row(s->grid, v), av_grid_col(s->grid, v));
  if (kind == 0) {
    av_notef(s->t,
             "The scan stops at %s: a wall hides the cell beside it from the cells behind, "
             "so a best path to that cell may have to turn here",
             where);
  } else {
    av_notef(s->t,
             "The diagonal scan stops at %s: a straight scan from it reaches the goal or a cell "
             "where a path may turn, so a best path may leave the diagonal here",
             where);
  }
}

// Walk back from the goal through the jump points, filling in the cells between them.
static AvInts mark_path(JumpPointSearch *s, const int *parent) {
  AvGrid *grid = s->grid;
  AvInts path = {0};
  av_push(&path, s->goal);
  int cell = s->goal;
  while (parent[cell] != -1) {
    int previous = parent[cell];
    int r = av_grid_row(grid, cell), c = av_grid_col(grid, cell);
    int dr = sign(av_grid_row(grid, previous) - r);
    int dc = sign(av_grid_col(grid, previous) - c);
    while (cell != previous) {
      r += dr;
      c += dc;
      cell = av_grid_cell(grid, r, c);
      av_push(&path, cell);
    }
  }
  for (int i = 0, j = path.len - 1; i < j; i++, j--) {
    int swap = path.items[i];
    path.items[i] = path.items[j];
    path.items[j] = swap;
  }
  for (int k = 0; k < path.len; k++) {
    av_grid_mark_cell(grid, path.items[k], "path");
  }
  return path;
}

// Return the cells of a cheapest path from start to the goal, or an empty list if there is none.
static AvInts search(JumpPointSearch *s, int start) {
  AvGrid *grid = s->grid;
  AvTracer *t = s->t;
  int *cost = AV_NEW(int, av_grid_size(grid));
  int *parent = AV_NEW(int, av_grid_size(grid));
  bool *done = AV_NEW(bool, av_grid_size(grid));
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    cost[cell] = -1;
    parent[cell] = -1;
  }
  AvPriorityQueue *open_set = av_priority_queue(t, "open", "grid");

  av_grid_mark_cell(grid, s->goal, "target");
  cost[start] = 0;
  s->shown[start] = true;
  av_grid_set_cell(grid, start, 0);
  av_grid_mark_cell(grid, start, "frontier");
  av_priority_queue_push(open_set, start, octile(grid, start, s->goal));

  while (!av_priority_queue_empty(open_set)) {
    int u = av_priority_queue_pop(open_set);
    if (done[u]) {
      continue;  // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    s->expanded += 1;
    av_set(t, "expanded", av_int(s->expanded));
    av_grid_mark_cell(grid, u, "active");
    if (u == s->goal) {
      break;
    }
    Step steps[8];
    int count = directions(s, u, parent[u], steps);
    for (int k = 0; k < count; k++) {
      int dr = steps[k].dr;
      int dc = steps[k].dc;
      av_set(t, "scan", av_str(compass_name(dr, dc)));
      int v = jump(s, av_grid_row(grid, u), av_grid_col(grid, u), dr, dc);
      if (v == -1 || done[v]) {
        continue;
      }
      explain(s, v, dr, dc);
      int candidate = cost[u] + octile(grid, u, v);
      if (cost[v] == -1 || candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = u;
        s->shown[v] = true;
        av_grid_set_cell(grid, v, candidate);
        av_grid_mark_cell(grid, v, "frontier");
        av_priority_queue_push(open_set, v, candidate + octile(grid, v, s->goal));
      }
    }
    av_grid_mark_cell(grid, u, "done");
  }

  if (!done[s->goal]) {
    av_note(t, "The open set is empty: there is no route to the goal");
    return (AvInts){0};
  }
  av_set(t, "path cost", av_int(cost[s->goal]));
  return mark_path(s, parent);
}

// How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.
// It uses one of the tracer's queues so that ties are broken the same way in every language.
static int a_star_expansions(const AvGrid *grid, AvTracer *t, int start, int goal) {
  int *cost = AV_NEW(int, av_grid_size(grid));
  bool *done = AV_NEW(bool, av_grid_size(grid));
  for (int cell = 0; cell < av_grid_size(grid); cell++) cost[cell] = -1;
  AvPriorityQueue *queue = av_priority_queue(t, "a-star", NULL);
  cost[start] = 0;
  av_priority_queue_push(queue, start, octile(grid, start, goal));
  int expanded = 0;
  while (!av_priority_queue_empty(queue)) {
    int u = av_priority_queue_pop(queue);
    if (done[u]) {
      continue;
    }
    done[u] = true;
    expanded += 1;
    if (u == goal) {
      break;
    }
    int r = av_grid_row(grid, u), c = av_grid_col(grid, u);
    for (int k = 0; k < 8; k++) {
      int dr = COMPASS[k].dr;
      int dc = COMPASS[k].dc;
      if (can_step(grid, r, c, dr, dc)) {
        int v = av_grid_cell(grid, r + dr, c + dc);
        int candidate = cost[u] + (dr == 0 || dc == 0 ? STRAIGHT : DIAGONAL);
        if (cost[v] == -1 || candidate < cost[v]) {
          cost[v] = candidate;
          av_priority_queue_push(queue, v, candidate + octile(grid, v, goal));
        }
      }
    }
  }
  return expanded;
}

// Return the cells of a cheapest path from start to goal, or an empty list if there is none.
// Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
static AvInts jump_point_search(AvGrid *grid, AvTracer *t, int start, int goal) {
  JumpPointSearch s = {grid, t, goal, AV_NEW(bool, av_grid_size(grid)), 0, 0, {false, false}};
  s.shown[goal] = true;
  AvInts path = search(&s, start);
  av_pause(t);  // the comparison is not part of the search: run it without recording
  int plain = a_star_expansions(grid, t, start, goal);
  av_resume(t);
  av_notef(t, "Jump point search took %d cells off its queue and scanned %d. A* on the same map takes %d cells off its queue",
           s.expanded, s.scanned, plain);
  return path;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *grid = av_grid(t, "grid", av_get(input, "grid"));
  const AvJson *start = av_get(input, "start");
  const AvJson *goal = av_get(input, "goal");
  jump_point_search(grid, t, av_grid_cell(grid, (int)av_at_int(start, 0), (int)av_at_int(start, 1)),
                    av_grid_cell(grid, (int)av_at_int(goal, 0), (int)av_at_int(goal, 1)));
}

ALGOVIZ_TOPIC("graphs/jump-point-search", run);
