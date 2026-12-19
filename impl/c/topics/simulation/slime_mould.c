// Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
// model of Physarum polycephalum.
//
// Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
// either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
// Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
// and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
// trail of their own, which pulls the network towards them.
#include "algoviz/topic.h"

static const double TAU = 6.283185307179586;
enum {
  HEADINGS = 16,  // an agent faces one of sixteen directions, 22.5 degrees apart
  TRACKED = 8,    // how many of the agents are drawn as points
};
static const double NEAR = 4.0;  // an agent this many cells from a food cell, or closer, counts as near it
static const char *const TOP_TENTH = "trail in the strongest tenth of cells";  // the chart's series
static const char *const NEAR_FOOD = "agents near food";

typedef struct {
  int column;
  int row;
} Cell;

typedef struct {
  const Cell *items;
  int count;
} Cells;

// The agents and the trail they share, in a square dish of `size` by `size` cells.
typedef struct {
  int size;
  double reach;  // how far ahead the sensors are, in cells
  int spread;    // how many headings the side sensors are from straight ahead
  int turn;      // how many headings an agent turns at a time
  double deposit;
  double decay;
  bool sensing;
  AvPrng *prng;
  double dx[HEADINGS];
  double dy[HEADINGS];
  int agents;
  double *x;
  double *y;
  int *heading;
  double *trail;    // trail[row * size + column]
  double *scratch;  // the next trail, while it is blurred
  double *sorted;   // the trail values, sorted, for concentration
} Colony;

static Colony *colony_new(int size, int agents, double reach, int spread, int turn, double deposit, double decay,
                          bool sensing, AvPrng *prng) {
  Colony *c = AV_NEW(Colony, 1);
  c->size = size;
  c->reach = reach;
  c->spread = spread;
  c->turn = turn;
  c->deposit = deposit;
  c->decay = decay;
  c->sensing = sensing;
  c->prng = prng;
  c->trail = AV_NEW(double, size * size);
  c->scratch = AV_NEW(double, size * size);
  c->sorted = AV_NEW(double, size * size);
  for (int h = 0; h < HEADINGS; h++) {
    c->dx[h] = av_cos(TAU * h / HEADINGS);
    c->dy[h] = av_sin(TAU * h / HEADINGS);
  }
  c->agents = agents;
  c->x = AV_NEW(double, agents);
  c->y = AV_NEW(double, agents);
  c->heading = AV_NEW(int, agents);
  for (int i = 0; i < agents; i++) {
    const double x = av_prng_next_double(prng) * size;
    const double y = av_prng_next_double(prng) * size;
    c->x[i] = x;
    c->y[i] = y;
    const int heading = av_prng_next_int(prng, HEADINGS);
    c->heading[i] = heading;
  }
  return c;
}

// The trail in the cell at (column, row); row 0 is the bottom of the dish.
static double trail_at(const Colony *c, int column, int row) { return c->trail[row * c->size + column]; }

static bool inside(const Colony *c, double x, double y) { return 0.0 <= x && x < c->size && 0.0 <= y && y < c->size; }

// The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge.
static double sensed(const Colony *c, int i, int heading) {
  const double x = c->x[i] + c->reach * c->dx[heading];
  const double y = c->y[i] + c->reach * c->dy[heading];
  if (!inside(c, x, y)) return -1.0;
  return c->trail[(int)y * c->size + (int)x];
}

// The heading agent i takes this step.
static int steer(Colony *c, int i) {
  const int heading = c->heading[i];
  const int left = (heading + c->turn) % HEADINGS;
  const int right = (heading + HEADINGS - c->turn) % HEADINGS;
  if (!c->sensing) {  // a blind agent wanders: straight on, left or right at random
    const int choice = av_prng_next_int(c->prng, 3);
    return choice == 0 ? heading : choice == 1 ? left : right;
  }
  const double ahead = sensed(c, i, heading);
  const double to_left = sensed(c, i, (heading + c->spread) % HEADINGS);
  const double to_right = sensed(c, i, (heading + HEADINGS - c->spread) % HEADINGS);
  if (ahead > to_left && ahead > to_right) return heading;
  if (ahead < to_left && ahead < to_right) {  // stronger on both sides: pick one at random
    const int choice = av_prng_next_int(c->prng, 2);
    return choice == 0 ? left : right;
  }
  if (to_left > to_right) return left;
  if (to_right > to_left) return right;
  return heading;
}

// Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty),
// times the decay factor.
static void blur(Colony *colony) {
  const int n = colony->size;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      double total = 0.0;
      for (int rr = r - 1; rr < r + 2; rr++) {
        for (int cc = c - 1; cc < c + 2; cc++) {
          if (0 <= rr && rr < n && 0 <= cc && cc < n) {
            total += colony->trail[rr * n + cc];
          }
        }
      }
      colony->scratch[r * n + c] = colony->decay * total / 9.0;
    }
  }
  double *old = colony->trail;
  colony->trail = colony->scratch;
  colony->scratch = old;
}

// Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades.
static void colony_step(Colony *c, const Cells *food, double food_amount) {
  for (int i = 0; i < c->agents; i++) {
    const int heading = steer(c, i);
    const double x = c->x[i] + c->dx[heading];
    const double y = c->y[i] + c->dy[heading];
    if (!inside(c, x, y)) {  // at the wall: stay put and face a random way
      c->heading[i] = av_prng_next_int(c->prng, HEADINGS);
      continue;
    }
    c->heading[i] = heading;
    c->x[i] = x;
    c->y[i] = y;
    c->trail[(int)y * c->size + (int)x] += c->deposit;
  }
  for (int k = 0; k < food->count; k++) {
    c->trail[food->items[k].row * c->size + food->items[k].column] += food_amount;
  }
  blur(c);
}

static int compare_reals(const void *a, const void *b) {
  const double x = *(const double *)a;
  const double y = *(const double *)b;
  return x < y ? -1 : x > y ? 1 : 0;
}

// The percentage of all the trail that lies in the strongest tenth of the cells.
static double concentration(const Colony *c) {
  const int count = c->size * c->size;
  double *values = c->sorted;
  memcpy(values, c->trail, sizeof(double) * (size_t)count);
  av_sort(values, count, sizeof(double), compare_reals);
  double total = 0.0;
  for (int k = 0; k < count; k++) total += values[k];
  if (total <= 0.0) return 0.0;
  double top = 0.0;
  for (int k = 0; k < count / 10; k++) {
    top += values[count - 1 - k];
  }
  return 100.0 * top / total;
}

// The percentage of the agents that are within `NEAR` cells of the centre of a food cell.
static double near_food(const Colony *colony, const Cells *food) {
  int count = 0;
  for (int i = 0; i < colony->agents; i++) {
    bool close = false;
    for (int k = 0; k < food->count; k++) {
      const double dx = colony->x[i] - (food->items[k].column + 0.5);
      const double dy = colony->y[i] - (food->items[k].row + 0.5);
      if (dx * dx + dy * dy <= NEAR * NEAR) close = true;
    }
    if (close) count++;
  }
  return 100.0 * count / colony->agents;
}

typedef struct {
  const Colony *colony;
  double bright;
} TrailContext;

static double trail_field(void *context, double x, double y) {
  const TrailContext *f = context;
  double value = trail_at(f->colony, (int)x, (int)y);
  if (value > f->bright) value = f->bright;
  return (int)(value * 1000.0 + 0.5) / 1000.0;
}

// Colour the plane by the trail, clipped at `bright` so that food does not outshine the paths.
static void show(const Colony *colony, AvPlane *plane, AvPlot *chart, const AvInts *points, const Cells *food,
                 double bright, int steps, AvTracer *t) {
  av_set(t, "step", av_int(steps));
  TrailContext context = {colony, bright};
  av_plane_field(plane, colony->size, colony->size, trail_field, &context, false);
  for (int k = 0; k < points->len; k++) {
    av_plane_move(plane, points->items[k], (int)colony->x[k], (int)colony->y[k]);
  }
  av_plot_add(chart, TOP_TENTH, steps, concentration(colony));
  if (food->count > 0) {
    av_plot_add(chart, NEAR_FOOD, steps, near_food(colony, food));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const int size = (int)av_get_int(input, "size");
  const int agents = (int)av_get_int(input, "agents");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Colony *colony = colony_new(size, agents, av_get_real(input, "reach"), (int)av_get_int(input, "spread"),
                              (int)av_get_int(input, "turn"), av_get_real(input, "deposit"),
                              av_get_real(input, "decay"), av_get_bool(input, "sensing"), &prng);
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(size - 1));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(size - 1));
  AvPlane *plane = av_plane(t, "dish", spec);
  const AvJson *food_list = av_get(input, "food");
  Cell *food_cells = AV_NEW(Cell, av_len(food_list));
  for (int k = 0; k < av_len(food_list); k++) {
    food_cells[k] = (Cell){(int)av_at_int(av_at(food_list, k), 0), (int)av_at_int(av_at(food_list, k), 1)};
  }
  const Cells food = {food_cells, av_len(food_list)};
  const char *series[2] = {TOP_TENTH, NEAR_FOOD};
  AvPlot *chart = av_plot(t, "gathering", series, food.count > 0 ? 2 : 1, "step", "percent");
  av_set(t, "agents", av_int(agents));
  for (int k = 0; k < food.count; k++) {
    av_plane_add_labelled(plane, food.items[k].column, food.items[k].row, "food", "diamond");
  }
  AvInts points = {0};
  const int tracked = agents < TRACKED ? agents : TRACKED;
  for (int k = 0; k < tracked; k++) {
    av_push(&points, av_plane_add(plane, (int)colony->x[k], (int)colony->y[k]));
  }
  const double bright = av_get_real(input, "bright");
  const double food_amount = av_get_real(input, "food_amount");
  const int total = (int)av_get_int(input, "steps");
  const int show_every = (int)av_get_int(input, "show_every");
  show(colony, plane, chart, &points, &food, bright, 0, t);
  for (int steps = 1; steps <= total; steps++) {
    colony_step(colony, &food, food_amount);
    if (steps % show_every == 0 || steps == total) {
      show(colony, plane, chart, &points, &food, bright, steps, t);
    }
  }
}

ALGOVIZ_TOPIC("simulation/slime-mould", run);
