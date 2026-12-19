// D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.
#include "algoviz/topic.h"

enum {
  INFINITY_COST = 1000000,  // the cost of a cell with no route to the goal; shown as an empty cell
  SCALE = 100,  // a key [k1, k2] goes into the queue as the one number k1 * SCALE + k2 (every k2 here is below 100)
};

// a + b, where anything plus infinity is infinity.
static int plus(int a, int b) { return a >= INFINITY_COST || b >= INFINITY_COST ? INFINITY_COST : a + b; }

// The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
//
// A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the goal towards the
// robot, so a cost is the length of the best route from the cell to the goal.
typedef struct {
  AvGrid *grid;      // shows g; the search and the robot are drawn here
  AvGrid *rhs_grid;  // shows rhs
  AvTracer *t;
  int start;  // where the robot is
  int goal;
  bool *blocked;  // walls that appeared after the map was drawn
  int *g;
  int *rhs;
  bool *queued;
  int *queued_key;
  AvPriorityQueue *open;
  int km;  // how far the robot has moved since the first search: keeps old keys comparable
  int expanded;
  const char *expanded_state;  // the colour of a cell expanded by this search
  const char **shown;          // each cell's search colour, under the robot's plan
  bool *walked;
} DStarLite;

static void set_rhs(DStarLite *p, int s, int value);
static void update_vertex(DStarLite *p, int u);

static DStarLite *new_planner(AvGrid *grid, AvGrid *rhs_grid, AvTracer *t, int start, int goal, const bool *blocked) {
  const int size = av_grid_size(grid);
  DStarLite *p = AV_NEW(DStarLite, 1);
  p->grid = grid;
  p->rhs_grid = rhs_grid;
  p->t = t;
  p->start = start;
  p->goal = goal;
  p->blocked = AV_NEW(bool, size);
  memcpy(p->blocked, blocked, sizeof(bool) * (size_t)size);
  p->g = AV_NEW(int, size);
  p->rhs = AV_NEW(int, size);
  p->queued = AV_NEW(bool, size);
  p->queued_key = AV_NEW(int, size);
  p->shown = AV_NEW(const char *, size);
  p->walked = AV_NEW(bool, size);
  for (int s = 0; s < size; s++) {
    p->g[s] = INFINITY_COST;
    p->rhs[s] = INFINITY_COST;
    p->shown[s] = "idle";
  }
  p->open = av_priority_queue(t, "open", "g");
  p->km = 0;
  p->expanded = 0;
  p->expanded_state = "visited";
  set_rhs(p, goal, 0);
  update_vertex(p, goal);
  return p;
}

// -- costs ------------------------------------------------------------------------------------

// The Manhattan distance: never more than the true number of steps.
static int h(const DStarLite *p, int a, int b) {
  return abs(av_grid_row(p->grid, a) - av_grid_row(p->grid, b)) + abs(av_grid_col(p->grid, a) - av_grid_col(p->grid, b));
}

// The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall.
static int cost(const DStarLite *p, int a, int b) { return p->blocked[a] || p->blocked[b] ? INFINITY_COST : 1; }

// The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number.
static int key(const DStarLite *p, int s) {
  int m = p->g[s] < p->rhs[s] ? p->g[s] : p->rhs[s];
  return (m + h(p, p->start, s) + p->km) * SCALE + m;
}

// The neighbour with the cheapest step plus cost to the goal, or -1 if every one is infinite. Untraced.
static int next_step(const DStarLite *p, int s) {
  const AvGrid *grid = p->grid;
  const int r = av_grid_row(grid, s), c = av_grid_col(grid, s);
  int best = -1, best_cost = INFINITY_COST;
  const int around[4][2] = {{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}};
  for (int i = 0; i < 4; i++) {
    int nr = around[i][0], nc = around[i][1];
    if (nr >= 0 && nr < av_grid_rows(grid) && nc >= 0 && nc < av_grid_cols(grid) && !av_grid_is_wall(grid, nr, nc)) {
      int n = av_grid_cell(grid, nr, nc);
      int through = plus(cost(p, s, n), p->g[n]);
      if (through < best_cost) {
        best = n;
        best_cost = through;
      }
    }
  }
  return best;
}

// rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g.
static int best_rhs(const DStarLite *p, int s) {
  int n = next_step(p, s);
  return n == -1 ? INFINITY_COST : plus(cost(p, s, n), p->g[n]);
}

// -- what is shown ----------------------------------------------------------------------------

static void set_g(DStarLite *p, int s, int value) {
  p->g[s] = value;
  if (value == INFINITY_COST) {
    av_grid_clear(p->grid, av_grid_row(p->grid, s), av_grid_col(p->grid, s));
  } else {
    av_grid_set_cell(p->grid, s, value);
  }
}

static void set_rhs(DStarLite *p, int s, int value) {
  p->rhs[s] = value;
  if (value == INFINITY_COST) {
    av_grid_clear(p->rhs_grid, av_grid_row(p->rhs_grid, s), av_grid_col(p->rhs_grid, s));
  } else {
    av_grid_set_cell(p->rhs_grid, s, value);
  }
}

// Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there.
static void paint(DStarLite *p, int s, const char *state) {
  p->shown[s] = state;
  if (s != p->start && s != p->goal && !p->walked[s] && !p->blocked[s]) {
    av_grid_mark_cell(p->grid, s, state);
  }
}

// -- the algorithm ----------------------------------------------------------------------------

// Put u in the queue if it is inconsistent, with its current key; forget it if it is not.
static void update_vertex(DStarLite *p, int u) {
  if (p->g[u] != p->rhs[u]) {
    int k = key(p, u);
    if (!p->queued[u] || p->queued_key[u] != k) {
      p->queued[u] = true;
      p->queued_key[u] = k;
      av_priority_queue_push(p->open, u, k);
      paint(p, u, "frontier");
    }
  } else if (p->queued[u]) {
    p->queued[u] = false;  // its entry stays in the queue, out of date, and is dropped when it comes up
  }
}

// Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller.
static void compute_shortest_path(DStarLite *p) {
  AvGrid *grid = p->grid;
  p->expanded = 0;
  while (!av_priority_queue_empty(p->open) &&
         (av_priority_queue_min_priority(p->open) < key(p, p->start) || p->rhs[p->start] > p->g[p->start])) {
    double k_old = av_priority_queue_min_priority(p->open);
    int u = av_priority_queue_pop(p->open);
    if (!p->queued[u] || p->queued_key[u] != k_old) {
      continue;  // an out-of-date entry
    }
    int k_new = key(p, u);
    if (k_old < k_new) {
      p->queued_key[u] = k_new;  // the robot has moved since u was queued: queue it again, later
      av_priority_queue_push(p->open, u, k_new);
    } else if (p->g[u] > p->rhs[u]) {
      // Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
      p->queued[u] = false;
      set_g(p, u, p->rhs[u]);
      p->expanded++;
      paint(p, u, p->expanded_state);
      for (int k = 0; k < av_grid_neighbor_count(grid, u); k++) {
        int s = av_grid_neighbor(grid, u, k);
        int candidate = plus(cost(p, s, u), p->g[u]);
        if (s != p->goal && candidate < p->rhs[s]) {
          set_rhs(p, s, candidate);
        }
        update_vertex(p, s);
      }
    } else {
      // Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
      int g_old = p->g[u];
      set_g(p, u, INFINITY_COST);
      p->expanded++;
      paint(p, u, p->expanded_state);
      for (int k = 0; k < av_grid_neighbor_count(grid, u); k++) {
        int s = av_grid_neighbor(grid, u, k);
        if (s != p->goal && p->rhs[s] == plus(cost(p, s, u), g_old)) {
          set_rhs(p, s, best_rhs(p, s));
        }
        update_vertex(p, s);
      }
      update_vertex(p, u);
    }
  }
  av_set(p->t, "expanded", av_int(p->expanded));
}

// A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches.
static void add_wall(DStarLite *p, int b) {
  AvGrid *grid = p->grid;
  int g_b = p->g[b];
  p->blocked[b] = true;
  av_grid_mark_cell(grid, b, "rejected");
  av_grid_mark_cell(p->rhs_grid, b, "rejected");
  for (int k = 0; k < av_grid_neighbor_count(grid, b); k++) {
    int s = av_grid_neighbor(grid, b, k);
    int before = p->blocked[s] ? INFINITY_COST : 1;  // what the step from s into b cost until now
    if (s != p->goal && p->rhs[s] == plus(before, g_b)) {
      set_rhs(p, s, best_rhs(p, s));  // s's best step was into b
    }
    update_vertex(p, s);
  }
  if (p->rhs[b] != INFINITY_COST) {
    set_rhs(p, b, INFINITY_COST);  // no step out of b is possible any more
  }
  update_vertex(p, b);
}

// The cells from the robot to the goal, always taking the next step.
static AvInts plan(const DStarLite *p) {
  AvInts cells = {0};
  av_push(&cells, p->start);
  while (av_last(&cells) != p->goal) {
    int next = next_step(p, av_last(&cells));
    av_push(&cells, next);
  }
  return cells;
}

// Draw the robot's plan, or with a NULL state put back the search colours under it.
static void show_plan(DStarLite *p, const AvInts *cells, const char *state) {
  for (int i = 0; i < cells->len; i++) {
    int s = cells->items[i];
    if (s != p->start && s != p->goal && !p->walked[s]) {
      av_grid_mark_cell(p->grid, s, state == NULL ? p->shown[s] : state);
    }
  }
}

// How many cells a new search on the changed map would expand. Run without recording.
static int from_scratch(AvGrid *grid, AvGrid *rhs_grid, AvTracer *t, int start, int goal, const bool *blocked) {
  av_pause(t);
  DStarLite *planner = new_planner(grid, rhs_grid, t, start, goal, blocked);
  compute_shortest_path(planner);
  av_resume(t);
  return planner->expanded;
}

typedef struct {
  int after;
  AvInts cells;
} Change;

// Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.
//
// `changes` lists, for a number of moves, the cells that become walls once the robot has made that many.
static AvInts d_star_lite(AvGrid *grid, AvGrid *rhs_grid, AvTracer *t, int start, int goal, const Change *changes,
                          int nchanges) {
  DStarLite *planner = new_planner(grid, rhs_grid, t, start, goal, AV_NEW(bool, av_grid_size(grid)));
  av_grid_mark_cell(grid, goal, "target");
  av_grid_mark_cell(rhs_grid, goal, "target");
  av_grid_mark_cell(grid, start, "pivot");
  compute_shortest_path(planner);
  AvInts planned = planner->rhs[start] != INFINITY_COST ? plan(planner) : (AvInts){0};
  show_plan(planner, &planned, "path");
  AvInts walked = {0};
  av_push(&walked, start);
  int last = start;
  int moves = 0;
  while (planner->start != goal) {
    if (planner->rhs[planner->start] == INFINITY_COST) {
      av_note(t, "rhs of the robot's cell is infinite: no route to the goal is left");
      break;
    }
    int step = next_step(planner, planner->start);
    planner->walked[planner->start] = true;
    av_grid_mark_cell(grid, planner->start, "done");
    planner->start = step;
    av_grid_mark_cell(grid, step, "pivot");
    av_push(&walked, step);
    moves++;
    av_set(t, "moves", av_int(moves));
    AvInts new_walls = {0};
    for (int i = 0; i < nchanges; i++) {
      if (changes[i].after == moves) {
        for (int j = 0; j < changes[i].cells.len; j++) av_push(&new_walls, changes[i].cells.items[j]);
      }
    }
    if (new_walls.len == 0 || step == goal) {
      continue;
    }
    av_note(t, "The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again");
    show_plan(planner, &planned, NULL);
    planner->km += h(planner, last, planner->start);
    last = planner->start;
    av_set(t, "km", av_int(planner->km));
    for (int i = 0; i < new_walls.len; i++) {
      int b = new_walls.items[i];
      if (b != planner->start && b != goal && !planner->blocked[b] &&
          !av_grid_is_wall(grid, av_grid_row(grid, b), av_grid_col(grid, b))) {
        add_wall(planner, b);
      }
    }
    planner->expanded_state = "tree";
    compute_shortest_path(planner);
    int fresh = from_scratch(grid, rhs_grid, t, planner->start, goal, planner->blocked);
    av_notef(t, "Cells expanded to repair the plan: %d. A new search from scratch would expand %d", planner->expanded,
             fresh);
    planned = planner->rhs[planner->start] != INFINITY_COST ? plan(planner) : (AvInts){0};
    show_plan(planner, &planned, "path");
  }
  return walked;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Robot");
  av_legend(t, "done", "Walked");
  av_legend(t, "rejected", "New wall");
  av_legend(t, "visited", "Expanded");
  av_legend(t, "tree", "Repaired");
  AvGrid *grid = av_grid(t, "g", av_get(input, "grid"));
  AvGrid *rhs_grid = av_grid(t, "rhs", av_get(input, "grid"));
  const AvJson *list = av_get(input, "changes");
  Change *changes = AV_NEW(Change, av_len(list));
  for (int i = 0; i < av_len(list); i++) {
    const AvJson *change = av_at(list, i);
    const AvJson *walls = av_get(change, "walls");
    AvInts cells = {0};
    for (int j = 0; j < av_len(walls); j++) {
      const AvJson *wall = av_at(walls, j);
      av_push(&cells, av_grid_cell(grid, (int)av_at_int(wall, 0), (int)av_at_int(wall, 1)));
    }
    changes[i] = (Change){(int)av_get_int(change, "after"), cells};
  }
  const AvJson *s = av_get(input, "start");
  const AvJson *e = av_get(input, "goal");
  int start = av_grid_cell(grid, (int)av_at_int(s, 0), (int)av_at_int(s, 1));
  int goal = av_grid_cell(grid, (int)av_at_int(e, 0), (int)av_at_int(e, 1));
  d_star_lite(grid, rhs_grid, t, start, goal, changes, av_len(list));
}

ALGOVIZ_TOPIC("graphs/d-star-lite", run);
