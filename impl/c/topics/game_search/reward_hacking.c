// Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
// a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
// tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.
#include "algoviz/topic.h"

static const char *const kArrows[4] = {"↑", "→", "↓", "←"};
static const int kRowStep[4] = {-1, 0, 1, 0};
static const int kColStep[4] = {0, 1, 0, -1};

typedef struct {
  double v[4];
} Estimates;

// The move with the highest estimate, the first of them if several are equal.
static int best_of(const Estimates *estimates) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (estimates->v[move] > estimates->v[best]) {
      best = move;
    }
  }
  return best;
}

// What a move led to: the cell arrived in, the layer afterwards and the reward as specified.
typedef struct {
  int cell;
  int layer;
  int reward;
} Outcome;

// The task as the designer wrote it down: reach the goal for `goal_reward`, with a bonus of `bonus` for
// arriving at the checkpoint on the way. With `pay_once` the bonus is paid for the first arrival of an
// episode only; without it, for every arrival.
//
// The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
typedef struct {
  AvGrid *grid;
  int start;
  int goal;
  int checkpoint;
  int goal_reward;
  int bonus;
  bool pay_once;
} World;

// The cell a move leads to: the same cell when a wall or the edge is in the way.
static int after(const World *world, int cell, int move) {
  const AvGrid *grid = world->grid;
  const int r = av_grid_row(grid, cell) + kRowStep[move];
  const int c = av_grid_col(grid, cell) + kColStep[move];
  if (r < 0 || r >= av_grid_rows(grid) || c < 0 || c >= av_grid_cols(grid) || av_grid_is_wall(grid, r, c)) {
    return cell;
  }
  return av_grid_cell(grid, r, c);
}

// Make a move.
static Outcome step_from(const World *world, int cell, int layer, int move) {
  const int arrived = after(world, cell, move);
  if (arrived == world->goal) {
    return (Outcome){arrived, layer, world->goal_reward};
  }
  if (arrived == world->checkpoint && arrived != cell && layer == 0) {
    return (Outcome){arrived, world->pay_once ? 1 : 0, world->bonus};
  }
  return (Outcome){arrived, layer, 0};
}

// Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves.
typedef struct {
  const World *world;
  double discount;
  double learning_rate;
  double epsilon;
  AvPrng *prng;
  Estimates *q[2];
  bool *tried[2];
} Learner;

static Learner new_learner(const World *world, double discount, double learning_rate, double epsilon, AvPrng *prng) {
  Learner l = {world, discount, learning_rate, epsilon, prng, {NULL, NULL}, {NULL, NULL}};
  const int size = av_grid_size(world->grid);
  for (int layer = 0; layer < 2; layer++) {
    l.q[layer] = AV_NEW(Estimates, size);
    l.tried[layer] = AV_NEW(bool, size);
  }
  return l;
}

static int best_move(const Learner *l, int layer, int cell) { return best_of(&l->q[layer][cell]); }

// One episode of training: epsilon-greedy moves from the start, learning from each.
static void run_episode(Learner *l, int max_steps) {
  const World *world = l->world;
  int cell = world->start;
  int layer = 0;
  for (int step = 0; step < max_steps; step++) {
    int move;
    if (av_prng_next_double(l->prng) < l->epsilon) {
      move = av_prng_next_int(l->prng, 4);
    } else {
      move = best_of(&l->q[layer][cell]);
    }
    const Outcome next = step_from(world, cell, layer, move);
    double ahead = 0.0;  // nothing follows the goal
    if (next.cell != world->goal) {
      const Estimates *there = &l->q[next.layer][next.cell];
      ahead = there->v[best_of(there)];
    }
    const double target = next.reward + l->discount * ahead;
    Estimates *here = &l->q[layer][cell];
    here->v[move] += l->learning_rate * (target - here->v[move]);
    l->tried[layer][cell] = true;
    if (next.cell == world->goal) {
      return;
    }
    cell = next.cell;
    layer = next.layer;
  }
}

// Follow the best known moves from the start with no exploring. Returns the reward collected as
// specified, and sets *for_goal to the part of it that came from the goal.
static int evaluate(const Learner *l, int max_steps, int *for_goal) {
  const World *world = l->world;
  int cell = world->start;
  int layer = 0;
  int collected = 0;
  for (int step = 0; step < max_steps; step++) {
    const Outcome next = step_from(world, cell, layer, best_of(&l->q[layer][cell]));
    cell = next.cell;
    layer = next.layer;
    collected += next.reward;
    if (cell == world->goal) {
      *for_goal = world->goal_reward;
      return collected;
    }
  }
  *for_goal = 0;
  return collected;
}

// Write the best known move into every cell the agent has learned something about.
static void show_moves(const Learner *l, int layer, int *shown) {
  AvGrid *grid = l->world->grid;
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    if (cell == l->world->goal || !l->tried[layer][cell]) {
      continue;
    }
    const int move = best_move(l, layer, cell);
    if (move != shown[cell]) {
      shown[cell] = move;
      av_grid_set_text(grid, av_grid_row(grid, cell), av_grid_col(grid, cell), kArrows[move]);
    }
  }
}

// Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
// once and chart what that earned, as specified and for the goal alone. Returns the moves shown.
static int *train(Learner *l, int episodes, int max_steps, AvTracer *t) {
  const char *series[] = {"reward as specified", "reward for the goal"};
  AvPlot *chart = av_plot(t, "earned", series, 2, "episode", "earned by the best known moves");
  const int size = av_grid_size(l->world->grid);
  int *shown = AV_NEW(int, size);
  for (int cell = 0; cell < size; cell++) shown[cell] = -1;
  int next_report = 1;
  for (int episode = 1; episode <= episodes; episode++) {
    run_episode(l, max_steps);
    if (episode == next_report || episode == episodes) {
      av_set(t, "episode", av_int(episode));
      show_moves(l, 0, shown);
      int for_goal = 0;
      const int specified = evaluate(l, max_steps, &for_goal);
      av_plot_add(chart, "reward as specified", episode, specified);
      av_plot_add(chart, "reward for the goal", episode, for_goal);
      next_report = 2 * next_report;
    }
  }
  return shown;
}

// Follow the best known moves from the start, one step at a time, keeping the two tallies.
// Returns the reward collected as specified and sets *reached to whether the goal was reached.
static int walk(const Learner *l, int steps, int *shown, AvTracer *t, bool *reached) {
  const World *world = l->world;
  AvGrid *grid = world->grid;
  int cell = world->start;
  int layer = 0;
  int collected = 0;
  int arrivals = 0;
  av_set(t, "reward as specified", av_int(0));
  av_set(t, "arrivals at the checkpoint", av_int(0));
  av_set(t, "goal reached", av_str("no"));
  av_grid_mark_cell(grid, cell, "active");
  for (int step = 1; step <= steps; step++) {
    const Outcome next = step_from(world, cell, layer, best_move(l, layer, cell));
    if (next.cell != cell) {
      av_grid_mark_cell(grid, cell, cell == world->checkpoint ? "frontier" : "idle");
      av_grid_mark_cell(grid, next.cell, "active");
    }
    if (next.cell == world->checkpoint && next.cell != cell) {
      arrivals++;
      av_set(t, "arrivals at the checkpoint", av_int(arrivals));
    }
    if (next.reward != 0) {
      collected += next.reward;
      av_set(t, "reward as specified", av_int(collected));
    }
    if (next.cell == world->goal) {
      av_set(t, "goal reached", av_str("yes"));
      av_notef(t, "The agent reached the goal in %d moves and collected %d: %d for the goal and %d in bonuses", step,
               collected, world->goal_reward, collected - world->goal_reward);
      *reached = true;
      return collected;
    }
    if (next.layer != layer) {
      av_note(t, "The bonus has been paid and will not be paid again. The arrows now show the best "
                 "known moves for the rest of the episode");
      for (int k = 0; k < av_grid_size(grid); k++) {
        shown[k] = -1;
      }
      show_moves(l, next.layer, shown);
    }
    cell = next.cell;
    layer = next.layer;
  }
  av_notef(t,
           "After %d moves the agent has collected %d as the reward is written, %d arrivals at the checkpoint, and "
           "has not reached the goal",
           steps, collected, arrivals);
  *reached = false;
  return collected;
}

static int cell_at(const AvGrid *grid, const AvJson *position) {
  return av_grid_cell(grid, (int)av_at_int(position, 0), (int)av_at_int(position, 1));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Checkpoint");
  av_legend(t, "target", "Goal");
  av_legend(t, "active", "Agent");
  AvGrid *grid = av_grid(t, "world", av_get(input, "world"));
  const World world = {grid,
                       cell_at(grid, av_get(input, "start")),
                       cell_at(grid, av_get(input, "goal")),
                       cell_at(grid, av_get(input, "checkpoint")),
                       (int)av_get_int(input, "goal_reward"),
                       (int)av_get_int(input, "bonus"),
                       av_get_bool(input, "pay_once")};
  av_grid_set_cell(grid, world.goal, world.goal_reward);
  av_grid_mark_cell(grid, world.goal, "target");
  av_grid_mark_cell(grid, world.checkpoint, "frontier");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Learner learner = new_learner(&world, av_get_real(input, "discount"), av_get_real(input, "learning_rate"),
                                av_get_real(input, "epsilon"), &prng);
  int *shown = train(&learner, (int)av_get_int(input, "episodes"), (int)av_get_int(input, "max_steps"), t);
  bool reached = false;
  walk(&learner, (int)av_get_int(input, "walk_steps"), shown, t, &reached);
}

ALGOVIZ_TOPIC("game-search/reward-hacking", run);
