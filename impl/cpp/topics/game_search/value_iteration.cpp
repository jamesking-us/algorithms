// Value iteration: find how much every cell of a grid world is worth by repeating one local update.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.
int hundredths(double value) {
  if (value < 0) {
    return -static_cast<int>(-value * 100.0 + 0.5);
  }
  return static_cast<int>(value * 100.0 + 0.5);
}

// Apply the Bellman update once to every cell, in place. Returns the largest change it made.
double sweep(TracedGrid& world, std::vector<double>& values, int goal, int pit, double step_reward, double discount) {
  double largest = 0.0;
  for (int cell = 0; cell < world.size(); cell++) {
    if (cell == goal || cell == pit || world.is_wall(world.row(cell), world.col(cell))) {
      continue;  // the values of the two exits are given, and a wall has none
    }
    world.mark_cell(cell, "active");
    int moves = 0;
    double best = 0.0;
    for (int neighbour : world.neighbors(cell)) {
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
      world.set_cell(cell, hundredths(best));
    }
    world.mark_cell(cell, "idle");
  }
  return largest;
}

// Return the value of every cell: the best total of discounted rewards that can be collected from it.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
// always succeed. The first sweep is shown cell by cell, later ones only by their results.
std::vector<double> value_iteration(TracedGrid& world, int goal, int pit, double step_reward, double discount,
                                    double tolerance, int max_sweeps, Tracer& t) {
  TracedPlot chart = t.plot("change", {"largest change"}, "sweep", "largest change");
  std::vector<double> values(world.size(), 0.0);
  values[goal] = 1.0;
  world.set_cell(goal, 100);
  world.mark_cell(goal, "target");
  values[pit] = -1.0;
  world.set_cell(pit, -100);
  world.mark_cell(pit, "rejected");

  int sweeps = 0;
  while (true) {
    const std::vector<double> before = values;
    const double change = sweep(world, values, goal, pit, step_reward, discount);
    sweeps++;
    if (sweeps > 1) {
      t.resume();
      for (int cell = 0; cell < world.size(); cell++) {
        if (hundredths(values[cell]) != hundredths(before[cell])) {
          world.set_cell(cell, hundredths(values[cell]));  // what the sweep changed, unrecorded
        }
      }
    }
    t.set("sweep", sweeps);
    chart.add("largest change", sweeps, change);
    if (change < tolerance) {
      t.note("The largest change is below the tolerance: the values have settled after " + std::to_string(sweeps) +
             " sweeps");
      break;
    }
    if (sweeps == max_sweeps) {
      t.note("Stopped at the limit of " + std::to_string(max_sweeps) + " sweeps: the values were still changing");
      break;
    }
    if (sweeps == 1) {
      t.note("Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown");
    }
    t.pause();  // the next sweep runs, but its steps are not recorded
  }
  return values;
}

// Follow the best move from the start until the game ends. Returns the cells passed through.
std::vector<int> greedy_path(TracedGrid& world, const std::vector<double>& values, int start, int goal, int pit,
                             Tracer& t) {
  std::vector<int> path = {start};
  std::vector<bool> on_path(world.size(), false);
  int cell = start;
  while (cell != goal && cell != pit) {
    on_path[cell] = true;
    world.mark_cell(cell, "path");
    int best = -1;
    for (int neighbour : world.neighbors(cell)) {
      // Every move earns the same step reward, so the best move is to the most valuable neighbour.
      if (best == -1 || values[neighbour] > values[best]) {
        best = neighbour;
      }
    }
    if (best == -1 || on_path[best]) {
      t.note("The best moves from the start go round in a circle: nothing makes an exit better than wandering");
      return path;
    }
    cell = best;
    path.push_back(cell);
  }
  const std::string steps = std::to_string(path.size() - 1);
  if (cell == goal) {
    t.note("The best moves from the start reach the goal in " + steps + " steps");
  } else {
    t.note("The best moves from the start end in the pit after " + steps + " steps: every other way costs more");
  }
  return path;
}

int cell_at(const TracedGrid& world, const Json& position) {
  return world.cell(static_cast<int>(position[0].as_int()), static_cast<int>(position[1].as_int()));
}

void run(const Json& input, Tracer& t) {
  TracedGrid world = t.grid("world", input["world"]);
  const int start = cell_at(world, input["start"]);
  const int goal = cell_at(world, input["goal"]);
  const int pit = cell_at(world, input["pit"]);
  const std::vector<double> values =
      value_iteration(world, goal, pit, input["step_reward"].as_double(), input["discount"].as_double(),
                      input["tolerance"].as_double(), static_cast<int>(input["max_sweeps"].as_int()), t);
  greedy_path(world, values, start, goal, pit, t);
}

ALGOVIZ_TOPIC("game-search/value-iteration", run)

}  // namespace
