// Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.
#include "algoviz/topic.h"

// The four straight steps, then the diagonals.
static const int STEPS[8][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}};

// The square root by Newton's iteration.
//
// Lengths along a line at any angle need real square roots. Newton's iteration is written out, with a fixed number
// of steps, so that all four languages of this site compute exactly the same numbers. In your own code, call the
// library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) {
    return 0.0;
  }
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 40; ++i) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// The straight-line distance between the centres of two cells.
static double distance(const AvGrid *grid, int a, int b) {
  int dr = av_grid_row(grid, a) - av_grid_row(grid, b);
  int dc = av_grid_col(grid, a) - av_grid_col(grid, b);
  return square_root(dr * dr + dc * dc);
}

static bool is_open(const AvGrid *grid, int r, int c) {
  return r >= 0 && r < av_grid_rows(grid) && c >= 0 && c < av_grid_cols(grid) && !av_grid_is_wall(grid, r, c);
}

// A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open.
static bool can_step(const AvGrid *grid, int r, int c, int dr, int dc) {
  return is_open(grid, r + dr, c + dc) && is_open(grid, r + dr, c) && is_open(grid, r, c + dc);
}

// The cells that the straight segment from the centre of a to the centre of b passes through, after a.
//
// Only whole numbers are used. `error` says which grid line the segment crosses next: a line between columns if it
// is positive, a line between rows if it is negative, and a corner of four cells if it is zero. At a corner the
// segment also touches the two cells beside it; with `corners` they are included.
static AvInts line_cells(const AvGrid *grid, int a, int b, bool corners) {
  int r = av_grid_row(grid, a), c = av_grid_col(grid, a);
  const int r_end = av_grid_row(grid, b), c_end = av_grid_col(grid, b);
  const int rows = abs(r_end - r), cols = abs(c_end - c);
  const int step_r = r_end > r ? 1 : -1;
  const int step_c = c_end > c ? 1 : -1;
  int error = cols - rows;
  AvInts cells = {0};
  while (r != r_end || c != c_end) {
    if (error > 0) {
      c += step_c;
      error -= 2 * rows;
    } else if (error < 0) {
      r += step_r;
      error += 2 * cols;
    } else {
      if (corners) {
        av_push(&cells, av_grid_cell(grid, r, c + step_c));
        av_push(&cells, av_grid_cell(grid, r + step_r, c));
      }
      r += step_r;
      c += step_c;
      error += 2 * cols - 2 * rows;
    }
    av_push(&cells, av_grid_cell(grid, r, c));
  }
  return cells;
}

// Whether the segment between the centres of a and b touches no wall.
static bool line_of_sight(const AvGrid *grid, int a, int b) {
  AvInts cells = line_cells(grid, a, b, true);
  for (int i = 0; i < cells.len; i++) {
    int cell = cells.items[i];
    if (av_grid_is_wall(grid, av_grid_row(grid, cell), av_grid_col(grid, cell))) {
      return false;
    }
  }
  return true;
}

static void reverse_ints(AvInts *v) {
  for (int i = 0, j = v->len - 1; i < j; i++, j--) {
    int swap = v->items[i];
    v->items[i] = v->items[j];
    v->items[j] = swap;
  }
}

// Return the turning points of a short any-angle path from start to goal, or an empty list if there is none.
static AvInts theta_star(AvGrid *grid, AvTracer *t, int start, int goal) {
  const int size = av_grid_size(grid);
  double *cost = AV_NEW(double, size);
  int *parent = AV_NEW(int, size);
  for (int k = 0; k < size; k++) parent[k] = -1;
  bool *done = AV_NEW(bool, size);
  AvPriorityQueue *open_set = av_priority_queue(t, "open", "grid");
  bool explained = false;
  int expanded = 0;

  av_grid_mark_cell(grid, goal, "target");
  parent[start] = start;
  av_grid_set_real(grid, av_grid_row(grid, start), av_grid_col(grid, start), 0.0);
  av_grid_mark_cell(grid, start, "frontier");
  av_priority_queue_push(open_set, start, distance(grid, start, goal));

  while (!av_priority_queue_empty(open_set)) {
    int u = av_priority_queue_pop(open_set);
    if (done[u]) {
      continue;  // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    expanded++;
    av_set(t, "expanded", av_int(expanded));
    av_grid_mark_cell(grid, u, "active");
    if (u == goal) {
      break;
    }
    const int r = av_grid_row(grid, u), c = av_grid_col(grid, u);
    for (int s = 0; s < 8; s++) {
      const int dr = STEPS[s][0], dc = STEPS[s][1];
      if (!can_step(grid, r, c, dr, dc)) {
        continue;
      }
      int v = av_grid_cell(grid, r + dr, c + dc);
      if (done[v]) {
        continue;
      }
      int p = parent[u];
      int via;
      double candidate;
      if (line_of_sight(grid, p, v)) {
        via = p;  // straight from u's parent, skipping u
        candidate = cost[p] + distance(grid, p, v);
      } else {
        via = u;  // one step from u, as in A*
        candidate = cost[u] + distance(grid, u, v);
      }
      if (parent[v] == -1 || candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = via;
        av_grid_set_real(grid, r + dr, c + dc, candidate);
        av_grid_mark_cell(grid, v, "frontier");
        av_priority_queue_push(open_set, v, candidate + distance(grid, v, goal));
        if (via != u && !explained) {
          explained = true;
          av_notef(t,
                   "(%d, %d) can see (%d, %d), the parent of (%d, %d): its cost is measured along the straight line "
                   "from there",
                   r + dr, c + dc, av_grid_row(grid, via), av_grid_col(grid, via), r, c);
        }
      }
    }
    av_grid_mark_cell(grid, u, "visited");
  }

  if (!done[goal]) {
    av_note(t, "The open set is empty: there is no route to the goal");
    return (AvInts){0};
  }
  AvInts points = {0};
  av_push(&points, goal);
  while (av_last(&points) != start) {
    int up = parent[av_last(&points)];
    av_push(&points, up);
  }
  reverse_ints(&points);
  for (int k = 1; k < points.len; ++k) {
    AvInts cells = line_cells(grid, points.items[k - 1], points.items[k], false);
    for (int i = 0; i < cells.len; i++) {
      av_grid_mark_cell(grid, cells.items[i], "path");
    }
  }
  for (int i = 0; i < points.len; i++) {
    av_grid_mark_cell(grid, points.items[i], "pivot");
  }
  av_set(t, "Theta* length", av_real(cost[goal]));
  return points;
}

// What plain A* found: its path, its length and how many cells it expanded.
typedef struct {
  AvInts path;
  double length;
  int expanded;
} AStarResult;

// Plain A* with the same eight steps and the same estimate.
static AStarResult a_star(const AvGrid *grid, AvTracer *t, int start, int goal) {
  const int size = av_grid_size(grid);
  double *cost = AV_NEW(double, size);
  int *parent = AV_NEW(int, size);
  for (int k = 0; k < size; k++) parent[k] = -1;
  bool *done = AV_NEW(bool, size);
  AvPriorityQueue *queue = av_priority_queue(t, "a-star queue", NULL);
  parent[start] = start;
  av_priority_queue_push(queue, start, distance(grid, start, goal));
  int expanded = 0;
  while (!av_priority_queue_empty(queue)) {
    int u = av_priority_queue_pop(queue);
    if (done[u]) {
      continue;
    }
    done[u] = true;
    expanded++;
    if (u == goal) {
      break;
    }
    const int r = av_grid_row(grid, u), c = av_grid_col(grid, u);
    for (int s = 0; s < 8; s++) {
      if (can_step(grid, r, c, STEPS[s][0], STEPS[s][1])) {
        int v = av_grid_cell(grid, r + STEPS[s][0], c + STEPS[s][1]);
        double candidate = cost[u] + distance(grid, u, v);
        if (parent[v] == -1 || candidate < cost[v]) {
          cost[v] = candidate;
          parent[v] = u;
          av_priority_queue_push(queue, v, candidate + distance(grid, v, goal));
        }
      }
    }
  }
  if (!done[goal]) {
    return (AStarResult){{0}, 0.0, expanded};
  }
  AvInts path = {0};
  av_push(&path, goal);
  while (av_last(&path) != start) {
    int up = parent[av_last(&path)];
    av_push(&path, up);
  }
  reverse_ints(&path);
  return (AStarResult){path, cost[goal], expanded};
}

// Run A* without recording it, and draw its path on a second copy of the map.
static void compare(const AvGrid *grid, AvGrid *a_star_grid, AvTracer *t, int start, int goal) {
  av_pause(t);
  AStarResult found = a_star(grid, t, start, goal);
  av_resume(t);
  av_grid_mark_cell(a_star_grid, goal, "target");
  for (int i = 0; i < found.path.len; i++) {
    av_grid_mark_cell(a_star_grid, found.path.items[i], "path");
  }
  av_set(t, "A* length", av_real(found.length));
  av_notef(t, "A* with the same eight steps can only turn at 45 or 90 degrees. It expanded %d cells", found.expanded);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Turning point");
  AvGrid *grid = av_grid(t, "map", av_get(input, "grid"));
  const AvJson *s = av_get(input, "start");
  const AvJson *e = av_get(input, "goal");
  int start = av_grid_cell(grid, (int)av_at_int(s, 0), (int)av_at_int(s, 1));
  int goal = av_grid_cell(grid, (int)av_at_int(e, 0), (int)av_at_int(e, 1));
  if (theta_star(grid, t, start, goal).len > 0) {
    AvGrid *a_star_grid = av_grid(t, "a-star", av_get(input, "grid"));
    compare(grid, a_star_grid, t, start, goal);
  }
}

ALGOVIZ_TOPIC("graphs/theta-star", run);
