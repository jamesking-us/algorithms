// Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
// updates its value of that move (as Q-learning does) and records in its model where the move led and what it
// earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
// happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
// Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//
// The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
// until a real move into the new wall corrects it. Several agents with different n run side by side on the same
// maze; one of them is drawn.
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The four moves, in the order of the model table's columns.
const std::vector<std::string> kArrows = {"↑", "→", "↓", "←"};
const int kRowStep[4] = {-1, 0, 1, 0};
const int kColStep[4] = {0, 1, 0, -1};

// What a move earned and the cell it led to.
struct Outcome {
  double reward = 0.0;
  int after = -1;  // -1: the move has not been made, so the model knows nothing about it
};

// The true world: open cells and walls, some of which can change. A move into a wall or off the grid leaves the
// agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0.
class Maze {
 public:
  Maze(TracedGrid& grid, int start, int goal, const std::vector<int>& closed)
      : grid(grid), start(start), goal(goal), closed(grid.size(), false) {
    for (int cell : closed) this->closed[cell] = true;
  }

  bool blocked(int r, int c) const {
    if (r < 0 || r >= grid.rows() || c < 0 || c >= grid.cols()) return true;
    return grid.is_wall(r, c) || closed[grid.cell(r, c)];
  }

  Outcome step(int cell, int move) const {
    const int r = grid.row(cell) + kRowStep[move];
    const int c = grid.col(cell) + kColStep[move];
    const int after = blocked(r, c) ? cell : grid.cell(r, c);
    return {after == goal ? 1.0 : 0.0, after};
  }

  // The fewest moves from the start to the goal, by breadth-first search.
  int shortest() const {
    std::vector<int> distance(grid.size(), -1);
    distance[start] = 0;
    std::vector<int> frontier = {start};
    std::size_t head = 0;
    while (head < frontier.size()) {
      const int cell = frontier[head];
      head++;
      for (int move = 0; move < 4; move++) {
        const int after = step(cell, move).after;
        if (distance[after] == -1) {
          distance[after] = distance[cell] + 1;
          frontier.push_back(after);
        }
      }
    }
    return distance[goal];
  }

  TracedGrid& grid;
  int start;
  int goal;
  std::vector<bool> closed;  // walls that are not walls of the grid itself and may open
};

using Moves = std::array<double, 4>;

// Q values for every move in every cell, a model of the moves made so far, and its own random numbers.
class Agent {
 public:
  Agent(const Maze& maze, int planning, double alpha, double gamma, double epsilon, std::uint64_t seed)
      : maze(maze),
        planning(planning),
        alpha_(alpha),
        gamma_(gamma),
        epsilon_(epsilon),
        prng_(seed),
        q(maze.grid.size(), Moves{0.0, 0.0, 0.0, 0.0}),
        model(maze.grid.size(), std::array<Outcome, 4>{}) {}

  // The moves with the highest Q value in a cell.
  std::vector<int> greedy(int cell) const {
    double best = q[cell][0];
    for (int move = 1; move < 4; move++) best = std::max(best, q[cell][move]);
    std::vector<int> moves;
    for (int move = 0; move < 4; move++) {
      if (q[cell][move] == best) moves.push_back(move);
    }
    return moves;
  }

  // Epsilon-greedy: usually a best move (ties broken at random), sometimes any move.
  int choose(int cell) {
    if (prng_.next_double() < epsilon_) return prng_.next_int(4);
    const std::vector<int> best = greedy(cell);
    if (best.size() == 1) return best[0];
    return best[prng_.next_int(static_cast<int>(best.size()))];
  }

  // The Q-learning update towards the reward plus the discounted value of the best next move.
  void update(int cell, int move, double reward, int after) {
    double future = 0.0;
    if (after != maze.goal) {
      future = q[after][0];
      for (int m = 1; m < 4; m++) future = std::max(future, q[after][m]);
    }
    q[cell][move] += alpha_ * (reward + gamma_ * future - q[cell][move]);
  }

  // One real episode from the start, with planning after every move. Returns the number of moves.
  int episode(int max_steps) {
    int cell = maze.start;
    int steps = 0;
    while (cell != maze.goal && steps < max_steps) {
      const int move = choose(cell);
      const Outcome outcome = maze.step(cell, move);
      update(cell, move, outcome.reward, outcome.after);
      if (model[cell][move].after == -1) seen.emplace_back(cell, move);
      model[cell][move] = outcome;
      for (int i = 0; i < planning; i++) {
        const auto [was, made] = seen[prng_.next_int(static_cast<int>(seen.size()))];
        const Outcome imagined = model[was][made];
        update(was, made, imagined.reward, imagined.after);
      }
      cell = outcome.after;
      steps++;
    }
    return steps;
  }

  const Maze& maze;
  int planning;

 private:
  double alpha_;
  double gamma_;
  double epsilon_;
  Prng prng_;

 public:
  std::vector<Moves> q;
  std::vector<std::array<Outcome, 4>> model;
  std::vector<std::pair<int, int>> seen;  // the moves in the model, in the order they were first made
};

// Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that gains a
// row for each cell the agent has moved from.
class View {
 public:
  View(Tracer& t, const Agent& agent, bool show_model)
      : agent_(agent),
        grid_(agent.maze.grid),
        arrows_(grid_.size(), ""),
        rows_(grid_.size(), -1),
        known_(grid_.size(), std::array<int, 4>{-2, -2, -2, -2}) {
    if (show_model) table_ = std::make_unique<TracedGrid>(t.table("model", {}, kArrows));
  }

  void show() {
    for (int cell = 0; cell < grid_.size(); cell++) {
      if (cell == agent_.maze.goal || grid_.is_wall(grid_.row(cell), grid_.col(cell))) continue;
      const int best = agent_.greedy(cell)[0];
      const std::string arrow = agent_.q[cell][best] > 0.0 ? kArrows[best] : "";
      if (arrow != arrows_[cell]) {
        arrows_[cell] = arrow;
        if (arrow.empty()) {
          grid_.clear(grid_.row(cell), grid_.col(cell));
        } else {
          grid_.set_text(grid_.row(cell), grid_.col(cell), arrow);
        }
      }
    }
    if (!table_) return;
    for (const auto& [cell, move] : agent_.seen) {
      const int after = agent_.model[cell][move].after;
      if (rows_[cell] == -1) rows_[cell] = table_->add_row(name(cell));
      if (known_[cell][move] != after) {
        if (known_[cell][move] != -2) table_->mark(rows_[cell], move, "rejected");
        known_[cell][move] = after;
        table_->set_text(rows_[cell], move, after == cell ? "stays" : name(after));
      }
    }
  }

 private:
  std::string name(int cell) const { return std::to_string(grid_.row(cell)) + "," + std::to_string(grid_.col(cell)); }

  const Agent& agent_;
  TracedGrid& grid_;
  std::vector<std::string> arrows_;
  std::vector<int> rows_;
  std::vector<std::array<int, 4>> known_;  // the destination each model cell shows
  std::unique_ptr<TracedGrid> table_;
};

int cell_at(const TracedGrid& grid, const Json& position) {
  return grid.cell(static_cast<int>(position[0].as_int()), static_cast<int>(position[1].as_int()));
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Goal");
  t.legend("active", "Start");
  t.legend("rejected", "Wall that moves / corrected by experience");
  TracedGrid grid = t.grid("maze", input["maze"]);
  const int start = cell_at(grid, input["start"]);
  const int goal = cell_at(grid, input["goal"]);
  std::vector<int> closed;
  for (const Json& position : input["closed"].as_array()) closed.push_back(cell_at(grid, position));
  Maze maze(grid, start, goal, closed);
  grid.mark_cell(start, "active");
  grid.mark_cell(goal, "target");
  for (int cell : closed) grid.mark_cell(cell, "rejected");
  const std::vector<int> plans = input["planning"].as_int_vector();
  const auto seed = static_cast<std::uint64_t>(input["seed"].as_int());
  std::vector<std::unique_ptr<Agent>> agents;
  for (int n : plans) {
    agents.push_back(std::make_unique<Agent>(maze, n, input["alpha"].as_double(), input["gamma"].as_double(),
                                             input["epsilon"].as_double(), seed));
  }
  const int shown = static_cast<int>(input["shown"].as_int());
  View view(t, *agents[shown], plans[shown] > 0);
  std::vector<std::string> names;
  for (int n : plans) names.push_back("n = " + std::to_string(n));
  TracedPlot chart = t.plot("steps per episode", names, "episode", "moves", PlotOptions{.log_y = true});
  chart.reference("shortest", maze.shortest());
  t.set("planning n", plans[shown]);
  const Json& change = input["change"];
  const int episodes = static_cast<int>(input["episodes"].as_int());
  const int max_steps = static_cast<int>(input["max_steps"].as_int());
  for (int episode = 1; episode <= episodes; episode++) {
    if (!change.is_null() && episode == change["episode"].as_int()) {
      for (const Json& position : change["close"].as_array()) {
        maze.closed[cell_at(grid, position)] = true;
        grid.mark_cell(cell_at(grid, position), "rejected");
      }
      for (const Json& position : change["open"].as_array()) {
        maze.closed[cell_at(grid, position)] = false;
        grid.mark_cell(cell_at(grid, position), "idle");
      }
      chart.reference("shortest", maze.shortest());
      t.note("The maze changes. The agents' models still describe the old maze until real moves correct them");
    }
    t.set("episode", episode);
    for (std::size_t a = 0; a < agents.size(); a++) {
      const int steps = agents[a]->episode(max_steps);
      chart.add(names[a], episode, steps);
    }
    view.show();
  }
  for (std::size_t a = 0; a < agents.size(); a++) {
    int cell = start;
    std::vector<bool> visited(grid.size(), false);
    int moves = 0;
    while (cell != goal && !visited[cell]) {
      visited[cell] = true;
      cell = maze.step(cell, agents[a]->greedy(cell)[0]).after;
      moves++;
    }
    const std::string result =
        cell == goal ? "reach the goal in " + std::to_string(moves) + " moves" : std::string("never reach the goal");
    t.note(names[a] + ": following its best moves from the start, it would " + result);
  }
}

ALGOVIZ_TOPIC("game-search/dyna-q", run)

}  // namespace
