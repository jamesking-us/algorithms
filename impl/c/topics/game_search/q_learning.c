// Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.
#include <string.h>

#include "algoviz/topic.h"

// The four moves, in the order of the table's columns.
static const char *const ARROWS[4] = {"↑", "→", "↓", "←"};
static const int ROW_STEP[4] = {-1, 0, 1, 0};
static const int COL_STEP[4] = {0, 1, 0, -1};

typedef struct {
  double of[4];
} Estimates;

typedef struct {
  bool of[4];
} Tried;

// A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.
static int hundredths(double value) {
  if (value < 0) {
    return -(int)(-value * 100.0 + 0.5);
  }
  return (int)(value * 100.0 + 0.5);
}

// The move with the highest estimate, the first of them if several are equal.
static int best_of(const Estimates *estimates) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (estimates->of[move] > estimates->of[best]) {
      best = move;
    }
  }
  return best;
}

// An agent in a grid world, and its estimate of every move in every cell.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
// move earns the step reward and always succeeds, except that a move into a wall or off the
// grid leaves the agent where it is.
typedef struct {
  AvGrid *world;
  int start;
  int goal;
  int pit;
  double step_reward;
  double discount;
  double learning_rate;
  double epsilon;
  AvPrng *prng;
  AvTracer *t;
  Estimates *q;
  Tried *tried;
  int *row_of;
  AvGrid *table;
} QLearning;

// The table has a row for every cell in which the agent has a choice to make.
static AvStrs choices(QLearning *a) {
  AvStrs labels = {0};
  for (int cell = 0; cell < av_grid_size(a->world); cell++) {
    if (cell != a->goal && cell != a->pit &&
        !av_grid_is_wall(a->world, av_grid_row(a->world, cell), av_grid_col(a->world, cell))) {
      a->row_of[cell] = labels.len;
      av_push(&labels, av_format("%d,%d", av_grid_row(a->world, cell), av_grid_col(a->world, cell)));
    }
  }
  return labels;
}

static QLearning q_learning_new(AvGrid *world, int start, int goal, int pit, double step_reward, double discount,
                                double learning_rate, double epsilon, AvPrng *prng, AvTracer *t) {
  const int size = av_grid_size(world);
  QLearning a = {world,  start, goal, pit, step_reward, discount, learning_rate, epsilon, prng, t,
                 AV_NEW(Estimates, size), AV_NEW(Tried, size), AV_NEW(int, size), NULL};
  for (int cell = 0; cell < size; cell++) {
    a.row_of[cell] = -1;
  }
  const AvStrs labels = choices(&a);
  // A table with no rows still needs a list of row labels, not NULL.
  static const char *const no_rows[1] = {""};
  a.table = av_table(t, "q", labels.len > 0 ? labels.items : no_rows, labels.len, ARROWS, 4);
  av_grid_set_cell(a.world, goal, 100);
  av_grid_mark_cell(a.world, goal, "target");
  av_grid_set_cell(a.world, pit, -100);
  av_grid_mark_cell(a.world, pit, "rejected");
  return a;
}

// The cell a move leads to: the same cell when a wall or the edge is in the way.
static int after(const QLearning *a, int cell, int move) {
  const int r = av_grid_row(a->world, cell) + ROW_STEP[move];
  const int c = av_grid_col(a->world, cell) + COL_STEP[move];
  if (r < 0 || r >= av_grid_rows(a->world) || c < 0 || c >= av_grid_cols(a->world) || av_grid_is_wall(a->world, r, c)) {
    return cell;
  }
  return av_grid_cell(a->world, r, c);
}

// What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move.
static double worth(const QLearning *a, int cell) {
  if (cell == a->goal) {
    return 1.0;
  }
  if (cell == a->pit) {
    return -1.0;
  }
  return a->q[cell].of[best_of(&a->q[cell])];
}

// Mostly the best move known so far, but now and then a random one, so that every move gets tried.
static int choose(QLearning *a, int cell) {
  if (av_prng_next_double(a->prng) < a->epsilon) {
    av_note(a->t, "A random move this time, to explore");
    return av_prng_next_int(a->prng, 4);
  }
  return best_of(&a->q[cell]);
}

// Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken.
static int run_episode(QLearning *a, int max_steps) {
  int cell = a->start;
  av_grid_mark_cell(a->world, cell, "active");
  int steps = 0;
  while (cell != a->goal && cell != a->pit && steps < max_steps) {
    const int move = choose(a, cell);
    av_grid_mark(a->table, a->row_of[cell], move, "active");
    const int arrived = after(a, cell, move);
    if (arrived != cell) {
      av_grid_mark_cell(a->world, cell, "idle");
      if (arrived != a->goal && arrived != a->pit) {
        av_grid_mark_cell(a->world, arrived, "active");
      }
    }
    steps++;

    // What the move turned out to be worth: its reward, and the discounted worth of where it led.
    const double target = a->step_reward + a->discount * worth(a, arrived);
    av_set(a->t, "target", av_int(hundredths(target)));
    const int before = hundredths(worth(a, cell));
    // Move the estimate part of the way from what it was towards the target.
    a->q[cell].of[move] += a->learning_rate * (target - a->q[cell].of[move]);
    a->tried[cell].of[move] = true;
    av_grid_set(a->table, a->row_of[cell], move, hundredths(a->q[cell].of[move]));
    if (hundredths(worth(a, cell)) != before) {
      av_grid_set_cell(a->world, cell, hundredths(worth(a, cell)));
    }
    av_grid_mark(a->table, a->row_of[cell], move, "idle");
    cell = arrived;
  }
  if (cell != a->goal && cell != a->pit) {
    av_grid_mark_cell(a->world, cell, "idle");
  }
  av_set(a->t, "target", av_null());
  return steps;
}

// Bring both tables up to date, given the estimates they showed last.
static void show_changes(QLearning *a, const Estimates *shown, const Tried *shown_tried) {
  for (int cell = 0; cell < av_grid_size(a->world); cell++) {
    if (a->row_of[cell] == -1) {
      continue;
    }
    for (int move = 0; move < 4; move++) {
      const bool changed = hundredths(a->q[cell].of[move]) != hundredths(shown[cell].of[move]);
      if (a->tried[cell].of[move] && (changed || !shown_tried[cell].of[move])) {
        av_grid_set(a->table, a->row_of[cell], move, hundredths(a->q[cell].of[move]));
      }
    }
    if (hundredths(worth(a, cell)) != hundredths(shown[cell].of[best_of(&shown[cell])])) {
      av_grid_set_cell(a->world, cell, hundredths(worth(a, cell)));
    }
  }
}

// Run the episodes. The first is shown move by move, the rest only by what they changed.
//
// The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
// The chart shows the average length of the episodes since the previous point.
static void learn(QLearning *a, int episodes, int max_steps) {
  static const char *const series[] = {"steps"};
  AvPlot *chart = av_plot(a->t, "length", series, 1, "episode", "steps per episode");
  const int size = av_grid_size(a->world);
  Estimates *shown = AV_NEW(Estimates, size);
  Tried *shown_tried = AV_NEW(Tried, size);
  memcpy(shown, a->q, sizeof(Estimates) * (size_t)size);
  memcpy(shown_tried, a->tried, sizeof(Tried) * (size_t)size);
  int next_report = 1;
  int steps = 0;
  int since = 0;
  av_set(a->t, "episode", av_int(1));
  for (int episode = 1; episode <= episodes; episode++) {
    steps += run_episode(a, max_steps);
    since++;
    if (episode != next_report && episode != episodes) {
      continue;
    }
    if (episode > 1) {
      av_resume(a->t);
      av_set(a->t, "episode", av_int(episode));
      show_changes(a, shown, shown_tried);
    }
    av_plot_add(chart, "steps", episode, (double)steps / since);
    if (episode == episodes) {
      break;
    }
    if (episode == 1) {
      av_note(a->t,
              "Later episodes repeat exactly these steps. From here on the tables are "
              "brought up to date after episodes 2, 4, 8 and so on");
    }
    memcpy(shown, a->q, sizeof(Estimates) * (size_t)size);
    memcpy(shown_tried, a->tried, sizeof(Tried) * (size_t)size);
    next_report = 2 * next_report;
    steps = 0;
    since = 0;
    av_pause(a->t);  // the episodes up to the next report run, but their steps are not recorded
  }
}

// Follow the best known move from the start until an exit. Returns the cells passed through.
static AvInts greedy_path(QLearning *a) {
  AvInts path = {0};
  av_push(&path, a->start);
  bool *on_path = AV_NEW(bool, av_grid_size(a->world));
  int cell = a->start;
  while (cell != a->goal && cell != a->pit) {
    on_path[cell] = true;
    av_grid_mark_cell(a->world, cell, "path");
    const int move = best_of(&a->q[cell]);
    av_grid_mark(a->table, a->row_of[cell], move, "path");
    cell = after(a, cell, move);
    if (on_path[cell]) {
      av_note(a->t, "The best known moves from the start never reach an exit: not enough has been learned yet");
      return path;
    }
    av_push(&path, cell);
  }
  const int steps = path.len - 1;
  if (cell == a->goal) {
    av_note(a->t, av_format("The best known moves from the start reach the goal in %d steps", steps));
  } else {
    av_note(a->t, av_format("The best known moves from the start end in the pit after %d steps", steps));
  }
  return path;
}

static int cell_at(const AvGrid *world, const AvJson *position) {
  return av_grid_cell(world, (int)av_at_int(position, 0), (int)av_at_int(position, 1));
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *world = av_grid(t, "world", av_get(input, "world"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  QLearning agent = q_learning_new(world, cell_at(world, av_get(input, "start")), cell_at(world, av_get(input, "goal")),
                                   cell_at(world, av_get(input, "pit")), av_get_real(input, "step_reward"),
                                   av_get_real(input, "discount"), av_get_real(input, "learning_rate"),
                                   av_get_real(input, "epsilon"), &prng, t);
  learn(&agent, (int)av_get_int(input, "episodes"), (int)av_get_int(input, "max_steps"));
  greedy_path(&agent);
}

ALGOVIZ_TOPIC("game-search/q-learning", run);
