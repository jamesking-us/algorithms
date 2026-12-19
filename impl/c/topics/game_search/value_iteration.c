// Value iteration: find how much every cell of a grid world is worth by repeating one local update.
#include "algoviz/topic.h"

// A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.
static int hundredths(double value) {
  if (value < 0) {
    return -(int)(-value * 100.0 + 0.5);
  }
  return (int)(value * 100.0 + 0.5);
}

// Apply the Bellman update once to every cell, in place. Returns the largest change it made.
static double sweep(AvGrid *world, double *values, int goal, int pit, double step_reward, double discount) {
  double largest = 0.0;
  for (int cell = 0; cell < av_grid_size(world); cell++) {
    if (cell == goal || cell == pit || av_grid_is_wall(world, av_grid_row(world, cell), av_grid_col(world, cell))) {
      continue;  // the values of the two exits are given, and a wall has none
    }
    av_grid_mark_cell(world, cell, "active");
    int moves = 0;
    double best = 0.0;
    for (int k = 0; k < av_grid_neighbor_count(world, cell); k++) {
      const int neighbour = av_grid_neighbor(world, cell, k);
      // A move earns the step reward now and the neighbour's value, discounted, from then on.
      const double worth = step_reward + discount * values[neighbour];
      if (moves == 0 || worth > best) {
        best = worth;
      }
      moves++;
    }
    if (moves > 0) {
      double change = best - values[cell];
      if (change < 0) {
        change = -change;
      }
      if (change > largest) {
        largest = change;
      }
      values[cell] = best;
      av_grid_set_cell(world, cell, hundredths(best));
    }
    av_grid_mark_cell(world, cell, "idle");
  }
  return largest;
}

// Return the value of every cell: the best total of discounted rewards that can be collected from it.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
// always succeed. The first sweep is shown cell by cell, later ones only by their results.
static double *value_iteration(AvGrid *world, int goal, int pit, double step_reward, double discount,
                               double tolerance, int max_sweeps, AvTracer *t) {
  static const char *const series[] = {"largest change"};
  AvPlot *chart = av_plot(t, "change", series, 1, "sweep", "largest change");
  const int size = av_grid_size(world);
  double *values = AV_NEW(double, size);  // zeroed
  values[goal] = 1.0;
  av_grid_set_cell(world, goal, 100);
  av_grid_mark_cell(world, goal, "target");
  values[pit] = -1.0;
  av_grid_set_cell(world, pit, -100);
  av_grid_mark_cell(world, pit, "rejected");

  double *before = AV_NEW(double, size);
  int sweeps = 0;
  while (true) {
    for (int cell = 0; cell < size; cell++) {
      before[cell] = values[cell];
    }
    const double change = sweep(world, values, goal, pit, step_reward, discount);
    sweeps++;
    if (sweeps > 1) {
      av_resume(t);
      for (int cell = 0; cell < size; cell++) {
        if (hundredths(values[cell]) != hundredths(before[cell])) {
          av_grid_set_cell(world, cell, hundredths(values[cell]));  // what the sweep changed, unrecorded
        }
      }
    }
    av_set(t, "sweep", av_int(sweeps));
    av_plot_add(chart, "largest change", sweeps, change);
    if (change < tolerance) {
      av_note(t, av_format("The largest change is below the tolerance: the values have settled after %d sweeps",
                           sweeps));
      break;
    }
    if (sweeps == max_sweeps) {
      av_note(t, av_format("Stopped at the limit of %d sweeps: the values were still changing", max_sweeps));
      break;
    }
    if (sweeps == 1) {
      av_note(t, "Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown");
    }
    av_pause(t);  // the next sweep runs, but its steps are not recorded
  }
  return values;
}

// Follow the best move from the start until the game ends. Returns the cells passed through.
static AvInts greedy_path(AvGrid *world, const double *values, int start, int goal, int pit, AvTracer *t) {
  AvInts path = {0};
  av_push(&path, start);
  bool *on_path = AV_NEW(bool, av_grid_size(world));
  int cell = start;
  while (cell != goal && cell != pit) {
    on_path[cell] = true;
    av_grid_mark_cell(world, cell, "path");
    int best = -1;
    for (int k = 0; k < av_grid_neighbor_count(world, cell); k++) {
      const int neighbour = av_grid_neighbor(world, cell, k);
      // Every move earns the same step reward, so the best move is to the most valuable neighbour.
      if (best == -1 || values[neighbour] > values[best]) {
        best = neighbour;
      }
    }
    if (best == -1 || on_path[best]) {
      av_note(t, "The best moves from the start go round in a circle: nothing makes an exit better than wandering");
      return path;
    }
    cell = best;
    av_push(&path, cell);
  }
  const int steps = path.len - 1;
  if (cell == goal) {
    av_note(t, av_format("The best moves from the start reach the goal in %d steps", steps));
  } else {
    av_note(t, av_format("The best moves from the start end in the pit after %d steps: every other way costs more",
                         steps));
  }
  return path;
}

static int cell_at(const AvGrid *world, const AvJson *position) {
  return av_grid_cell(world, (int)av_at_int(position, 0), (int)av_at_int(position, 1));
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *world = av_grid(t, "world", av_get(input, "world"));
  const int start = cell_at(world, av_get(input, "start"));
  const int goal = cell_at(world, av_get(input, "goal"));
  const int pit = cell_at(world, av_get(input, "pit"));
  const double *values =
      value_iteration(world, goal, pit, av_get_real(input, "step_reward"), av_get_real(input, "discount"),
                      av_get_real(input, "tolerance"), (int)av_get_int(input, "max_sweeps"), t);
  greedy_path(world, values, start, goal, pit, t);
}

ALGOVIZ_TOPIC("game-search/value-iteration", run);
