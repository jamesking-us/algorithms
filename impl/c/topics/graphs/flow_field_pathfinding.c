// Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//
// When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
// the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
// one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
// arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
// still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
// that stays inside the cells it passes through.
#include "algoviz/topic.h"

typedef struct {
  int r;
  int c;
} Cell;

typedef struct {
  double x;
  double y;
} Point;

typedef AV_VEC(Cell) Cells;
typedef AV_VEC(Point) Points;

static const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // up, right, down, left: the order ties are broken in
static const char *const ARROWS[4] = {"↑", "→", "↓", "←"};
enum { SHARP = 3 };  // field samples along each side of a cell, so that cells show as blocks

// A table of whole numbers, one per cell, row by row.
typedef struct {
  int rows;
  int cols;
  int *values;
} Table;

static Table new_table(int rows, int cols, int fill) {
  Table a = {rows, cols, AV_NEW(int, rows * cols)};
  for (int k = 0; k < rows * cols; k++) a.values[k] = fill;
  return a;
}

static int *at(const Table *a, int r, int c) { return &a->values[r * a->cols + c]; }
static char cell(const char *const *cells, int r, int c) { return cells[r][c]; }

// Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none).
static Table distances(const char *const *cells, int rows, int cols, Cell goal, AvGrid *cost) {
  Table dist = new_table(rows, cols, -1);
  *at(&dist, goal.r, goal.c) = 0;
  av_grid_set(cost, goal.r, goal.c, 0);
  Cells queue = {0};
  av_push(&queue, goal);
  for (int head = 0; head < queue.len; head++) {
    const int r = queue.items[head].r, c = queue.items[head].c;
    for (int s = 0; s < 4; s++) {
      const int nr = r + STEPS[s][0], nc = c + STEPS[s][1];
      if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cell(cells, nr, nc) != '#' && *at(&dist, nr, nc) < 0) {
        *at(&dist, nr, nc) = *at(&dist, r, c) + 1;
        av_grid_set(cost, nr, nc, *at(&dist, nr, nc));
        av_push(&queue, (Cell){nr, nc});
      }
    }
  }
  return dist;
}

// Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none).
static Table flow(const Table *dist, AvGrid *cost) {
  const int rows = dist->rows, cols = dist->cols;
  Table arrow = new_table(rows, cols, -1);
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (*at(dist, r, c) <= 0) continue;  // a wall, an unreachable cell or the goal itself
      for (int k = 0; k < 4; k++) {        // the first neighbour one step nearer the goal
        const int nr = r + STEPS[k][0], nc = c + STEPS[k][1];
        if (0 <= nr && nr < rows && 0 <= nc && nc < cols && *at(dist, nr, nc) == *at(dist, r, c) - 1) {
          *at(&arrow, r, c) = k;
          break;
        }
      }
      av_grid_set_text(cost, r, c, ARROWS[*at(&arrow, r, c)]);
    }
  }
  return arrow;
}

// Whether open cell a goes before open cell b in A*.
static bool better(Cell a, Cell b, const Table *g, Cell goal) {
  const int ha = abs(a.r - goal.r) + abs(a.c - goal.c);
  const int hb = abs(b.r - goal.r) + abs(b.c - goal.c);
  const int fa = *at(g, a.r, a.c) + ha, fb = *at(g, b.r, b.c) + hb;
  if (fa != fb) return fa < fb;
  if (ha != hb) return ha < hb;
  return a.r != b.r ? a.r < b.r : a.c < b.c;
}

// A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
// The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell.
static int a_star(const char *const *cells, int rows, int cols, Cell start, Cell goal) {
  Table g = new_table(rows, cols, -1);
  Table closed = new_table(rows, cols, 0);
  *at(&g, start.r, start.c) = 0;
  Cells frontier = {0};
  av_push(&frontier, start);
  int expanded = 0;
  while (frontier.len > 0) {
    int pick = 0;
    for (int i = 1; i < frontier.len; i++)
      if (better(frontier.items[i], frontier.items[pick], &g, goal)) pick = i;
    const int r = frontier.items[pick].r, c = frontier.items[pick].c;
    av_remove(&frontier, pick);
    if (*at(&closed, r, c)) continue;
    *at(&closed, r, c) = 1;
    expanded++;
    if (r == goal.r && c == goal.c) break;
    for (int s = 0; s < 4; s++) {
      const int nr = r + STEPS[s][0], nc = c + STEPS[s][1];
      if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cell(cells, nr, nc) != '#' && !*at(&closed, nr, nc)) {
        if (*at(&g, nr, nc) < 0 || *at(&g, r, c) + 1 < *at(&g, nr, nc)) {
          *at(&g, nr, nc) = *at(&g, r, c) + 1;
          av_push(&frontier, (Cell){nr, nc});
        }
      }
    }
  }
  return expanded;
}

// Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b.
static double area2(Point a, Point b, Point c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

static bool same_point(Point a, Point b) { return a.x == b.x && a.y == b.y; }

typedef struct {
  Point left;
  Point right;
} Gate;

typedef AV_VEC(Gate) Gates;

// The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
// A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point.
static Gates portals(const Cells *route, int rows) {
  const Point first = {(double)route->items[0].c, (double)(rows - 1 - route->items[0].r)};
  Gates edges = {0};
  av_push(&edges, (Gate){first, first});
  for (int k = 0; k + 1 < route->len; k++) {
    const int r = route->items[k].r, c = route->items[k].c;
    const int nr = route->items[k + 1].r, nc = route->items[k + 1].c;
    const double x = c, y = rows - 1 - r;
    const int dx = nc - c, dy = r - nr;                 // the step, with y pointing up
    const double mx = x + dx * 0.5, my = y + dy * 0.5;  // the middle of the shared edge
    // The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
    av_push(&edges, (Gate){{mx - dy * 0.5, my + dx * 0.5}, {mx + dy * 0.5, my - dx * 0.5}});
  }
  const Cell end = av_last(route);
  const Point last = {(double)end.c, (double)(rows - 1 - end.r)};
  av_push(&edges, (Gate){last, last});
  return edges;
}

// Draw a named path through the points.
static void draw_path(AvPlane *crowd, const char *name, const Point *points, int n, const char *state) {
  double *xy = AV_NEW(double, 2 * n + 1);
  for (int k = 0; k < n; k++) {
    xy[2 * k] = points[k].x;
    xy[2 * k + 1] = points[k].y;
  }
  av_plane_path(crowd, name, xy, n, false, state);
}

// Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last.
static void turn(Points *corners, Point p, AvPlane *crowd) {
  if (same_point(p, av_last(corners))) return;
  if (corners->len >= 2 && area2(corners->items[corners->len - 2], av_last(corners), p) == 0.0) {
    av_last(corners) = p;
    draw_path(crowd, "taut path", corners->items, corners->len, "path");
  } else {
    av_push(corners, p);
    av_plane_extend(crowd, "taut path", p.x, p.y);
  }
}

// The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
// passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path.
static Points funnel(const Gates *gates, AvPlane *crowd) {
  Point apex = gates->items[0].left, left = apex, right = apex;
  int apex_at = 0, left_at = 0, right_at = 0;
  Points corners = {0};
  av_push(&corners, apex);
  draw_path(crowd, "taut path", corners.items, corners.len, "path");
  int i = 1;
  while (i < gates->len) {
    const Point new_left = gates->items[i].left, new_right = gates->items[i].right;
    if (area2(apex, right, new_right) >= 0.0) {  // the right side can swing in (or stay)
      if (same_point(apex, right) || area2(apex, left, new_right) < 0.0) {
        right = new_right;
        right_at = i;
      } else {  // it would cross the left side: the left end is a corner
        turn(&corners, left, crowd);
        apex = right = left;
        apex_at = right_at = left_at;
        i = apex_at + 1;
        continue;
      }
    }
    if (area2(apex, left, new_left) <= 0.0) {  // the left side can swing in (or stay)
      if (same_point(apex, left) || area2(apex, right, new_left) > 0.0) {
        left = new_left;
        left_at = i;
      } else {  // it would cross the right side: the right end is a corner
        turn(&corners, right, crowd);
        apex = left = right;
        apex_at = left_at = right_at;
        i = apex_at + 1;
        continue;
      }
    }
    const Point sides[] = {left, apex, right};
    draw_path(crowd, "funnel", sides, 3, "frontier");
    i++;
  }
  av_plane_path(crowd, "funnel", NULL, 0, false, NULL);
  turn(&corners, av_last(gates).left, crowd);
  return corners;
}

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

// The length of a path, with square roots by Newton's method.
static double length(const Points *points) {
  double total = 0.0;
  for (int k = 0; k + 1 < points->len; k++) {
    const Point a = points->items[k];
    const Point b = points->items[k + 1];
    total += square_root((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
  }
  return total;
}

// The number to one decimal place, written the same way in every language.
static const char *decimal(double value) {
  const int tenths = (int)(value * 10.0 + 0.5);
  return av_format("%d.%d", tenths / 10, tenths % 10);
}

typedef struct {
  const char *name;
  int r, c;
} Agent;

// What the field shows: each cell's distance to the goal.
typedef struct {
  const Table *dist;
  int rows;
  int cols;
} FieldContext;

static double distance_field(void *context, double x, double y) {
  const FieldContext *f = context;
  int row = (int)(y + 0.5);
  int col = (int)(x + 0.5);
  if (row > f->rows - 1) row = f->rows - 1;
  if (col > f->cols - 1) col = f->cols - 1;
  return (double)*at(f->dist, f->rows - 1 - row, col);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Goal");
  av_legend(t, "frontier", "Funnel");
  av_legend(t, "path", "Taut path");
  av_legend(t, "visited", "Cells walked");
  av_legend(t, "rejected", "Wall");
  const AvJson *map = av_get(input, "map");
  const char *const *cells = av_as_strs(map);
  const int rows = av_len(map), cols = (int)strlen(cells[0]);
  Cell goal = {0, 0};
  for (int r = rows - 1; r >= 0; r--)
    for (int c = cols - 1; c >= 0; c--)
      if (cell(cells, r, c) == 'G') goal = (Cell){r, c};
  AV_VEC(Agent) agents = {0};
  for (const char *name = "ABCDEF"; *name; name++)
    for (int r = 0; r < rows; r++)
      for (int c = 0; c < cols; c++)
        if (cell(cells, r, c) == *name) av_push(&agents, (Agent){av_format("%c", *name), r, c});
  AvJson *grid_spec = av_json_object();
  av_json_put(grid_spec, "cells", av_json(map));
  AvGrid *cost = av_grid(t, "cost", grid_spec);
  AvJson *plane_spec = av_json_object();
  av_json_put(plane_spec, "x_min", av_real(-0.5));
  av_json_put(plane_spec, "x_max", av_real(cols - 0.5));
  av_json_put(plane_spec, "y_min", av_real(-0.5));
  av_json_put(plane_spec, "y_max", av_real(rows - 0.5));
  AvPlane *crowd = av_plane(t, "crowd", plane_spec);
  for (int r = 0; r < rows; r++) {  // each run of wall cells along a row is one shaded rectangle
    int c = 0;
    while (c < cols) {
      if (cell(cells, r, c) != '#') {
        c++;
        continue;
      }
      int end = c;
      while (end + 1 < cols && cell(cells, r, end + 1) == '#') end++;
      const double y = rows - 1 - r, from = c - 0.5, to = end + 0.5;
      const double xy[] = {from, y - 0.5, to, y - 0.5, to, y + 0.5, from, y + 0.5};
      av_plane_filled_path(crowd, av_format("wall %d.%d", r + 1, c + 1), xy, 4, "rejected");
      c = end + 1;
    }
  }
  const int goal_dot = av_plane_add_labelled(crowd, goal.c, rows - 1 - goal.r, "goal", "diamond");
  av_plane_mark(crowd, goal_dot, "target");
  int *dots = AV_NEW(int, agents.len);
  for (int k = 0; k < agents.len; k++) {
    dots[k] = av_plane_add_labelled(crowd, agents.items[k].c, rows - 1 - agents.items[k].r, agents.items[k].name, "dot");
  }
  av_grid_mark(cost, goal.r, goal.c, "target");

  av_note(t, "One breadth-first search, outwards from the goal, gives every cell its distance to the goal");
  const Table dist = distances(cells, rows, cols, goal, cost);
  int searched = 0;
  for (int k = 0; k < rows * cols; k++)
    if (dist.values[k] >= 0) searched++;
  FieldContext field = {&dist, rows, cols};
  av_plane_field(crowd, SHARP * cols, SHARP * rows, distance_field, &field, false);
  av_note(t, "Each cell points to its nearest neighbour: the flow field");
  const Table arrow = flow(&dist, cost);

  av_note(t, "Every agent follows the arrow under it, all at once");
  Cell *where = AV_NEW(Cell, agents.len);
  for (int k = 0; k < agents.len; k++) where[k] = (Cell){agents.items[k].r, agents.items[k].c};
  Cells route = {0};
  av_push(&route, where[0]);
  bool moving = true;
  int tick = 0;
  while (moving) {
    moving = false;
    tick++;
    for (int k = 0; k < agents.len; k++) {
      const int r = where[k].r, c = where[k].c;
      if (*at(&dist, r, c) > 0) {
        const int dr = STEPS[*at(&arrow, r, c)][0], dc = STEPS[*at(&arrow, r, c)][1];
        where[k] = (Cell){r + dr, c + dc};
        av_plane_move(crowd, dots[k], c + dc, rows - 1 - (r + dr));
        moving = true;
        if (k == 0) av_push(&route, where[k]);
      }
    }
    av_set(t, "tick", av_int(tick));
  }

  const char *series[] = {"A* for each agent"};
  AvPlot *chart = av_plot_with(t, "cells searched", series, 1, "agents", "cells",
                               ((AvPlotOptions){.steps = series, .step_count = 1}));
  av_plot_reference(chart, "one flow field", searched);
  int total = 0;
  av_plot_add(chart, "A* for each agent", 0, 0);
  for (int k = 0; k < agents.len; k++) {
    total += a_star(cells, rows, cols, (Cell){agents.items[k].r, agents.items[k].c}, goal);
    av_plot_add(chart, "A* for each agent", (double)(k + 1), total);
  }
  av_set(t, "flow field cells", av_int(searched));
  av_set(t, "A* cells", av_int(total));

  const char *name = agents.items[0].name;
  const int walked = route.len - 1;
  av_notef(t, "Agent %s walked %d steps along cell centres; pull that path tight", name, walked);
  Points centres = {0};
  for (int k = 0; k < route.len; k++) {
    av_push(&centres, (Point){(double)route.items[k].c, (double)(rows - 1 - route.items[k].r)});
  }
  draw_path(crowd, "cells walked", centres.items, centres.len, "visited");
  const Gates gates = portals(&route, rows);
  const Points corners = funnel(&gates, crowd);
  const int bends = corners.len - 2;
  av_notef(t, "Taut path: %d%s%s long instead of %d", bends, bends == 1 ? " corner, " : " corners, ",
           decimal(length(&corners)), walked);
}

ALGOVIZ_TOPIC("graphs/flow-field-pathfinding", run);
