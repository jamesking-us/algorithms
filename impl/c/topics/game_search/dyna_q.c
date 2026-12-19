// Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
// updates its value of that move (as Q-learning does) and records in its model where the move led and what it
// earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
// happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
// Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//
// The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
// until a real move into the new wall corrects it. Several agents with different n run side by side on the same
// maze; one of them is drawn.
#include "algoviz/topic.h"

// The four moves, in the order of the model table's columns.
static const char *const kArrows[4] = {"↑", "→", "↓", "←"};
static const int kRowStep[4] = {-1, 0, 1, 0};
static const int kColStep[4] = {0, 1, 0, -1};

// What a move earned and the cell it led to.
typedef struct {
  double reward;
  int after;  // -1: the move has not been made, so the model knows nothing about it
} Outcome;

// The true world: open cells and walls, some of which can change. A move into a wall or off the grid leaves the
// agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0.
typedef struct {
  AvGrid *grid;
  int start;
  int goal;
  bool *closed;  // walls that are not walls of the grid itself and may open
} Maze;

static bool blocked(const Maze *maze, int r, int c) {
  const AvGrid *grid = maze->grid;
  if (r < 0 || r >= av_grid_rows(grid) || c < 0 || c >= av_grid_cols(grid)) return true;
  return av_grid_is_wall(grid, r, c) || maze->closed[av_grid_cell(grid, r, c)];
}

static Outcome step_from(const Maze *maze, int cell, int move) {
  const AvGrid *grid = maze->grid;
  const int r = av_grid_row(grid, cell) + kRowStep[move];
  const int c = av_grid_col(grid, cell) + kColStep[move];
  const int after = blocked(maze, r, c) ? cell : av_grid_cell(grid, r, c);
  return (Outcome){after == maze->goal ? 1.0 : 0.0, after};
}

// The fewest moves from the start to the goal, by breadth-first search.
static int shortest(const Maze *maze) {
  const int size = av_grid_size(maze->grid);
  int *distance = AV_NEW(int, size);
  for (int cell = 0; cell < size; cell++) distance[cell] = -1;
  distance[maze->start] = 0;
  AvInts frontier = {0};
  av_push(&frontier, maze->start);
  int head = 0;
  while (head < frontier.len) {
    const int cell = frontier.items[head];
    head++;
    for (int move = 0; move < 4; move++) {
      const int after = step_from(maze, cell, move).after;
      if (distance[after] == -1) {
        distance[after] = distance[cell] + 1;
        av_push(&frontier, after);
      }
    }
  }
  return distance[maze->goal];
}

typedef struct {
  double v[4];
} Moves;

typedef struct {
  Outcome v[4];
} Model;

typedef struct {
  int cell;
  int move;
} Made;

// Q values for every move in every cell, a model of the moves made so far, and its own random numbers.
typedef struct {
  const Maze *maze;
  int planning;
  double alpha;
  double gamma;
  double epsilon;
  AvPrng prng;
  Moves *q;
  Model *model;
  AV_VEC(Made) seen;  // the moves in the model, in the order they were first made
} Agent;

static Agent *new_agent(const Maze *maze, int planning, double alpha, double gamma, double epsilon, uint64_t seed) {
  const int size = av_grid_size(maze->grid);
  Agent *agent = AV_NEW(Agent, 1);
  agent->maze = maze;
  agent->planning = planning;
  agent->alpha = alpha;
  agent->gamma = gamma;
  agent->epsilon = epsilon;
  agent->prng = av_prng(seed);
  agent->q = AV_NEW(Moves, size);
  agent->model = AV_NEW(Model, size);
  for (int cell = 0; cell < size; cell++) {
    for (int move = 0; move < 4; move++) agent->model[cell].v[move] = (Outcome){0.0, -1};
  }
  return agent;
}

// The moves with the highest Q value in a cell, in *moves; returns how many.
static int greedy(const Agent *agent, int cell, int moves[4]) {
  const Moves *q = &agent->q[cell];
  double best = q->v[0];
  for (int move = 1; move < 4; move++) {
    if (best < q->v[move]) best = q->v[move];
  }
  int count = 0;
  for (int move = 0; move < 4; move++) {
    if (q->v[move] == best) moves[count++] = move;
  }
  return count;
}

static int first_greedy(const Agent *agent, int cell) {
  int moves[4];
  greedy(agent, cell, moves);
  return moves[0];
}

// Epsilon-greedy: usually a best move (ties broken at random), sometimes any move.
static int choose(Agent *agent, int cell) {
  if (av_prng_next_double(&agent->prng) < agent->epsilon) return av_prng_next_int(&agent->prng, 4);
  int best[4];
  const int count = greedy(agent, cell, best);
  if (count == 1) return best[0];
  return best[av_prng_next_int(&agent->prng, count)];
}

// The Q-learning update towards the reward plus the discounted value of the best next move.
static void update(Agent *agent, int cell, int move, double reward, int after) {
  double future = 0.0;
  if (after != agent->maze->goal) {
    future = agent->q[after].v[0];
    for (int m = 1; m < 4; m++) {
      if (future < agent->q[after].v[m]) future = agent->q[after].v[m];
    }
  }
  Moves *here = &agent->q[cell];
  here->v[move] += agent->alpha * (reward + agent->gamma * future - here->v[move]);
}

// One real episode from the start, with planning after every move. Returns the number of moves.
static int episode_of(Agent *agent, int max_steps) {
  const Maze *maze = agent->maze;
  int cell = maze->start;
  int steps = 0;
  while (cell != maze->goal && steps < max_steps) {
    const int move = choose(agent, cell);
    const Outcome outcome = step_from(maze, cell, move);
    update(agent, cell, move, outcome.reward, outcome.after);
    if (agent->model[cell].v[move].after == -1) av_push(&agent->seen, (Made){cell, move});
    agent->model[cell].v[move] = outcome;
    for (int i = 0; i < agent->planning; i++) {
      const Made made = agent->seen.items[av_prng_next_int(&agent->prng, agent->seen.len)];
      const Outcome imagined = agent->model[made.cell].v[made.move];
      update(agent, made.cell, made.move, imagined.reward, imagined.after);
    }
    cell = outcome.after;
    steps++;
  }
  return steps;
}

// Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that gains a
// row for each cell the agent has moved from.
typedef struct {
  const Agent *agent;
  AvGrid *grid;
  int *arrows;  // the arrow each cell shows, -1 for none
  int *rows;
  int (*known)[4];  // the destination each model cell shows
  AvGrid *table;    // NULL when the model is not shown
} View;

static View new_view(AvTracer *t, const Agent *agent, bool show_model) {
  AvGrid *grid = agent->maze->grid;
  const int size = av_grid_size(grid);
  View view = {agent, grid, AV_NEW(int, size), AV_NEW(int, size), av_alloc(sizeof(int[4]) * (size_t)size), NULL};
  for (int cell = 0; cell < size; cell++) {
    view.arrows[cell] = -1;
    view.rows[cell] = -1;
    for (int move = 0; move < 4; move++) view.known[cell][move] = -2;
  }
  static const char *const no_rows[1] = {NULL};
  if (show_model) view.table = av_table(t, "model", no_rows, 0, kArrows, 4);
  return view;
}

static const char *cell_name(const View *view, int cell) {
  return av_format("%d,%d", av_grid_row(view->grid, cell), av_grid_col(view->grid, cell));
}

static void show(View *view) {
  const Agent *agent = view->agent;
  AvGrid *grid = view->grid;
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    if (cell == agent->maze->goal || av_grid_is_wall(grid, av_grid_row(grid, cell), av_grid_col(grid, cell))) continue;
    const int best = first_greedy(agent, cell);
    const int arrow = agent->q[cell].v[best] > 0.0 ? best : -1;
    if (arrow != view->arrows[cell]) {
      view->arrows[cell] = arrow;
      if (arrow == -1) {
        av_grid_clear(grid, av_grid_row(grid, cell), av_grid_col(grid, cell));
      } else {
        av_grid_set_text(grid, av_grid_row(grid, cell), av_grid_col(grid, cell), kArrows[arrow]);
      }
    }
  }
  if (view->table == NULL) return;
  for (int k = 0; k < agent->seen.len; k++) {
    const int cell = agent->seen.items[k].cell;
    const int move = agent->seen.items[k].move;
    const int after = agent->model[cell].v[move].after;
    if (view->rows[cell] == -1) view->rows[cell] = av_grid_add_row(view->table, cell_name(view, cell));
    if (view->known[cell][move] != after) {
      if (view->known[cell][move] != -2) av_grid_mark(view->table, view->rows[cell], move, "rejected");
      view->known[cell][move] = after;
      av_grid_set_text(view->table, view->rows[cell], move, after == cell ? "stays" : cell_name(view, after));
    }
  }
}

static int cell_at(const AvGrid *grid, const AvJson *position) {
  return av_grid_cell(grid, (int)av_at_int(position, 0), (int)av_at_int(position, 1));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Goal");
  av_legend(t, "active", "Start");
  av_legend(t, "rejected", "Wall that moves / corrected by experience");
  AvGrid *grid = av_grid(t, "maze", av_get(input, "maze"));
  const int start = cell_at(grid, av_get(input, "start"));
  const int goal = cell_at(grid, av_get(input, "goal"));
  const AvJson *closed = av_get(input, "closed");
  Maze maze = {grid, start, goal, AV_NEW(bool, av_grid_size(grid))};
  for (int k = 0; k < av_len(closed); k++) maze.closed[cell_at(grid, av_at(closed, k))] = true;
  av_grid_mark_cell(grid, start, "active");
  av_grid_mark_cell(grid, goal, "target");
  for (int k = 0; k < av_len(closed); k++) av_grid_mark_cell(grid, cell_at(grid, av_at(closed, k)), "rejected");
  const int *plans = av_as_ints(av_get(input, "planning"));
  const int agent_count = av_len(av_get(input, "planning"));
  const uint64_t seed = (uint64_t)av_get_int(input, "seed");
  Agent **agents = AV_NEW(Agent *, agent_count);
  for (int a = 0; a < agent_count; a++) {
    agents[a] = new_agent(&maze, plans[a], av_get_real(input, "alpha"), av_get_real(input, "gamma"),
                          av_get_real(input, "epsilon"), seed);
  }
  const int shown = (int)av_get_int(input, "shown");
  View view = new_view(t, agents[shown], plans[shown] > 0);
  const char **names = AV_NEW(const char *, agent_count);
  for (int a = 0; a < agent_count; a++) names[a] = av_format("n = %d", plans[a]);
  AvPlot *chart = av_plot_with(t, "steps per episode", names, agent_count, "episode", "moves",
                               ((AvPlotOptions){.log_y = true}));
  av_plot_reference(chart, "shortest", shortest(&maze));
  av_set(t, "planning n", av_int(plans[shown]));
  const AvJson *change = av_get(input, "change");
  const int episodes = (int)av_get_int(input, "episodes");
  const int max_steps = (int)av_get_int(input, "max_steps");
  for (int episode = 1; episode <= episodes; episode++) {
    if (!av_is_null(change) && episode == av_get_int(change, "episode")) {
      const AvJson *close = av_get(change, "close");
      for (int k = 0; k < av_len(close); k++) {
        maze.closed[cell_at(grid, av_at(close, k))] = true;
        av_grid_mark_cell(grid, cell_at(grid, av_at(close, k)), "rejected");
      }
      const AvJson *open = av_get(change, "open");
      for (int k = 0; k < av_len(open); k++) {
        maze.closed[cell_at(grid, av_at(open, k))] = false;
        av_grid_mark_cell(grid, cell_at(grid, av_at(open, k)), "idle");
      }
      av_plot_reference(chart, "shortest", shortest(&maze));
      av_note(t, "The maze changes. The agents' models still describe the old maze until real moves correct them");
    }
    av_set(t, "episode", av_int(episode));
    for (int a = 0; a < agent_count; a++) {
      const int steps = episode_of(agents[a], max_steps);
      av_plot_add(chart, names[a], episode, steps);
    }
    show(&view);
  }
  for (int a = 0; a < agent_count; a++) {
    int cell = start;
    bool *visited = AV_NEW(bool, av_grid_size(grid));
    int moves = 0;
    while (cell != goal && !visited[cell]) {
      visited[cell] = true;
      cell = step_from(&maze, cell, first_greedy(agents[a], cell)).after;
      moves++;
    }
    const char *result = cell == goal ? av_format("reach the goal in %d moves", moves) : "never reach the goal";
    av_notef(t, "%s: following its best moves from the start, it would %s", names[a], result);
  }
}

ALGOVIZ_TOPIC("game-search/dyna-q", run);
