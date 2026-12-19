// Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
// expert does in the states the expert visits and plays that back; a state the expert never showed gets a
// default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
// have done in every state the learner reached, adds those answers to the table and repeats.
#include "algoviz/topic.h"

static const char *const ARROWS[4] = {"↑", "→", "↓", "←"};  // the four moves, in the order they are tried
static const int ROW_STEP[4] = {-1, 0, 1, 0};
static const int COL_STEP[4] = {0, 1, 0, -1};
enum { DOWN = 2 };

// A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
// The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
// of making its move. The expert's own demonstrations never slip.
typedef struct {
  AvGrid *grid;
  int start;
  int goal;
  double slip;
  AvPrng *prng;
  int *distance;
} World;

// The cell a move leads to: the same cell when a wall or the edge is in the way.
static int after(const World *world, int cell, int move) {
  const AvGrid *grid = world->grid;
  const int r = av_grid_row(grid, cell) + ROW_STEP[move];
  const int c = av_grid_col(grid, cell) + COL_STEP[move];
  if (r < 0 || r >= av_grid_rows(grid) || c < 0 || c >= av_grid_cols(grid) || av_grid_is_wall(grid, r, c)) {
    return cell;
  }
  return av_grid_cell(grid, r, c);
}

static World new_world(AvGrid *grid, int start, int goal, double slip, AvPrng *prng) {
  const int size = av_grid_size(grid);
  World world = {grid, start, goal, slip, prng, AV_NEW(int, size)};
  for (int cell = 0; cell < size; cell++) world.distance[cell] = -1;
  // The expert knows the map: it heads for the goal by the shortest way from wherever it is.
  world.distance[goal] = 0;
  AvInts queue = {0};
  av_push(&queue, goal);
  int head = 0;
  while (head < queue.len) {  // breadth-first search outwards from the goal
    const int cell = queue.items[head];
    head++;
    for (int move = 0; move < 4; move++) {
      const int beside = after(&world, cell, move);
      if (world.distance[beside] == -1) {
        world.distance[beside] = world.distance[cell] + 1;
        av_push(&queue, beside);
      }
    }
  }
  return world;
}

// What the expert would do here: the first move that brings the goal one step closer.
static int expert_move(const World *world, int cell) {
  for (int move = 0; move < 4; move++) {
    if (world->distance[after(world, cell, move)] < world->distance[cell]) {
      return move;
    }
  }
  return 0;  // only at the goal, or where the goal cannot be reached
}

// The move actually made when the learner intends `move`: now and then it slides down instead.
static int slipped(World *world, int move) {
  const double u = av_prng_next_double(world->prng);
  return u >= world->slip ? move : DOWN;
}

static bool is_open(const World *world, int cell) {
  return !av_grid_is_wall(world->grid, av_grid_row(world->grid, cell), av_grid_col(world->grid, cell));
}

// A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
// learner plays the default: the move that is the answer in the largest number of labelled cells.
typedef struct {
  World *world;
  AvGrid *view;
  AvTracer *t;
  int *label;   // the expert's move for each cell it has labelled
  int queries;  // how many times the expert has been asked
  int default_move;
  int *shown;
} Learner;

static Learner new_learner(World *world, AvGrid *view, AvTracer *t) {
  const int size = av_grid_size(world->grid);
  Learner l = {world, view, t, AV_NEW(int, size), 0, 0, AV_NEW(int, size)};
  for (int cell = 0; cell < size; cell++) {
    l.label[cell] = -1;
    l.shown[cell] = -1;
  }
  return l;
}

static int move_of(const Learner *l, int cell) {
  const int labelled = l->label[cell];
  return labelled != -1 ? labelled : l->default_move;
}

static bool labelled(const Learner *l, int cell) { return l->label[cell] != -1; }

// Add the expert's answer for one cell to the table.
static void ask_expert(Learner *l, int cell) {
  l->queries++;
  if (!labelled(l, cell)) {
    l->label[cell] = expert_move(l->world, cell);
    av_grid_mark_cell(l->view, cell, "done");
  }
}

// Retrain: work out the default move again and bring the picture up to date.
static void fit(Learner *l) {
  const AvGrid *grid = l->world->grid;
  int counts[4] = {0, 0, 0, 0};
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    if (l->label[cell] != -1) {
      counts[l->label[cell]]++;
    }
  }
  l->default_move = 0;
  for (int candidate = 1; candidate < 4; candidate++) {
    if (counts[candidate] > counts[l->default_move]) {
      l->default_move = candidate;
    }
  }
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    if (!is_open(l->world, cell) || cell == l->world->goal) {
      continue;
    }
    if (move_of(l, cell) != l->shown[cell]) {
      l->shown[cell] = move_of(l, cell);
      av_grid_set_text(l->view, av_grid_row(grid, cell), av_grid_col(grid, cell), ARROWS[move_of(l, cell)]);
    }
  }
}

// Behaviour cloning's data: the expert walks from the start to the goal and every cell it
// passes through is labelled with the move it made there.
static void demonstrate(Learner *l, int max_steps) {
  const World *world = l->world;
  int cell = world->start;
  int steps = 0;
  while (cell != world->goal && steps < max_steps) {
    ask_expert(l, cell);
    cell = after(world, cell, expert_move(world, cell));
    steps++;
  }
}

// One episode of the learner acting on its own table, with slips. Fills `visited` with the cells
// it stood in and returns whether it reached the goal.
static bool walk(Learner *l, int max_steps, bool shown, AvInts *visited) {
  World *world = l->world;
  int cell = world->start;
  visited->len = 0;
  if (shown) {
    av_grid_mark_cell(l->view, cell, "active");
  }
  while (cell != world->goal && visited->len < max_steps) {
    av_push(visited, cell);
    const int made = slipped(world, move_of(l, cell));
    const int arrived = after(world, cell, made);
    if (shown && arrived != cell) {
      av_grid_mark_cell(l->view, cell, labelled(l, cell) ? "done" : "idle");
      av_grid_mark_cell(l->view, arrived, "active");
    }
    cell = arrived;
  }
  if (shown) {
    av_grid_mark_cell(l->view, cell, cell == world->goal ? "target" : labelled(l, cell) ? "done" : "idle");
  }
  return cell == world->goal;
}

// The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move.
static int success_rate(Learner *l, int trials, int max_steps, bool shown) {
  int reached = 0;
  AvInts visited = {0};
  for (int trial = 0; trial < trials; trial++) {
    const bool success = walk(l, max_steps, shown && trial == 0, &visited);
    if (trial == 0 && shown) {
      av_notef(l->t, "The learner's first test walk %s", success ? "reaches the goal" : "never reaches the goal");
    }
    reached += success ? 1 : 0;
  }
  return (100 * reached) / trials;
}

// Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
// expert labels where it went) or by cloning alone (the expert simply demonstrates again).
// Returns the success rate after cloning and after every round.
static AvInts train(Learner *l, const char *method, int demos, int rounds, int rollouts, int trials, int max_steps,
                    AvPlot *chart, AvTracer *t) {
  for (int demo = 0; demo < demos; demo++) {
    demonstrate(l, max_steps);
  }
  fit(l);
  AvInts rates = {0};
  AvInts visited = {0};
  for (int round = 0; round <= rounds; round++) {
    if (round > 0) {
      for (int rollout = 0; rollout < rollouts; rollout++) {
        if (strcmp(method, "dagger") == 0) {
          walk(l, max_steps, false, &visited);
          for (int k = 0; k < visited.len; k++) {
            ask_expert(l, visited.items[k]);
          }
        } else {
          demonstrate(l, max_steps);
        }
      }
      fit(l);
    }
    av_set(t, "round", av_int(round));
    av_set(t, "expert queries", av_int(l->queries));
    int count = 0;
    for (int cell = 0; cell < av_grid_size(l->world->grid); cell++) {
      count += l->label[cell] != -1 ? 1 : 0;
    }
    av_set(t, "labelled cells", av_int(count));
    const int rate = success_rate(l, trials, max_steps, round == 0 || round == rounds);
    av_push(&rates, rate);
    av_plot_add(chart, "success", round, rate);
    av_set(t, "success %", av_int(rate));
  }
  return rates;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Labelled by the expert");
  av_legend(t, "active", "Learner");
  av_legend(t, "target", "Goal");
  AvGrid *grid = av_grid(t, "expert", av_get(input, "world"));
  AvGrid *view = av_grid(t, "learner", av_get(input, "world"));
  const AvJson *at_start = av_get(input, "start");
  const AvJson *at_goal = av_get(input, "goal");
  const int start = av_grid_cell(grid, (int)av_at_int(at_start, 0), (int)av_at_int(at_start, 1));
  const int goal = av_grid_cell(grid, (int)av_at_int(at_goal, 0), (int)av_at_int(at_goal, 1));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  World world = new_world(grid, start, goal, av_get_real(input, "slip"), &prng);
  av_grid_mark_cell(grid, goal, "target");
  av_grid_mark_cell(view, goal, "target");
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    if (cell != goal && is_open(&world, cell)) {
      av_grid_set_text(grid, av_grid_row(grid, cell), av_grid_col(grid, cell), ARROWS[expert_move(&world, cell)]);
    }
  }
  const char *series[] = {"success"};
  AvPlot *chart = av_plot(t, "success rate", series, 1, "round", "walks that reach the goal, %");
  Learner learner = new_learner(&world, view, t);
  const char *method = av_get_str(input, "method");
  const int rounds = (int)av_get_int(input, "rounds");
  const AvInts rates =
      train(&learner, method, (int)av_get_int(input, "demos"), rounds, (int)av_get_int(input, "rollouts"),
            (int)av_get_int(input, "trials"), (int)av_get_int(input, "max_steps"), chart, t);
  if (av_last(&rates) == 100) {
    av_notef(t, "After %d rounds every test walk reaches the goal", rounds);
  } else if (strcmp(method, "dagger") == 0) {
    av_notef(t, "After %d rounds %d%% of the test walks reach the goal", rounds, av_last(&rates));
  } else {
    av_notef(t, "More demonstrations of the same path add nothing: still %d%% after %d rounds", av_last(&rates),
             rounds);
  }
}

ALGOVIZ_TOPIC("game-search/imitation-learning", run);
