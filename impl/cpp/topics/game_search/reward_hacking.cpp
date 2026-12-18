// Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
// a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
// tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> kArrows = {"↑", "→", "↓", "←"};
const int kRowStep[4] = {-1, 0, 1, 0};
const int kColStep[4] = {0, 1, 0, -1};

using Estimates = std::array<double, 4>;

// The move with the highest estimate, the first of them if several are equal.
int best_of(const Estimates& estimates) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (estimates[move] > estimates[best]) {
      best = move;
    }
  }
  return best;
}

// What a move led to: the cell arrived in, the layer afterwards and the reward as specified.
struct Outcome {
  int cell;
  int layer;
  int reward;
};

// The task as the designer wrote it down: reach the goal for `goal_reward`, with a bonus of `bonus` for
// arriving at the checkpoint on the way. With `pay_once` the bonus is paid for the first arrival of an
// episode only; without it, for every arrival.
//
// The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
struct World {
  TracedGrid& grid;
  int start;
  int goal;
  int checkpoint;
  int goal_reward;
  int bonus;
  bool pay_once;

  // The cell a move leads to: the same cell when a wall or the edge is in the way.
  int after(int cell, int move) const {
    const int r = grid.row(cell) + kRowStep[move];
    const int c = grid.col(cell) + kColStep[move];
    if (r < 0 || r >= grid.rows() || c < 0 || c >= grid.cols() || grid.is_wall(r, c)) {
      return cell;
    }
    return grid.cell(r, c);
  }

  // Make a move.
  Outcome step(int cell, int layer, int move) const {
    const int arrived = after(cell, move);
    if (arrived == goal) {
      return {arrived, layer, goal_reward};
    }
    if (arrived == checkpoint && arrived != cell && layer == 0) {
      return {arrived, pay_once ? 1 : 0, bonus};
    }
    return {arrived, layer, 0};
  }
};

// Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves.
class Learner {
 public:
  Learner(const World& world, double discount, double learning_rate, double epsilon, Prng& prng)
      : world_(world), discount_(discount), learning_rate_(learning_rate), epsilon_(epsilon), prng_(prng) {
    for (int layer = 0; layer < 2; layer++) {
      q_[layer].assign(world.grid.size(), Estimates{0.0, 0.0, 0.0, 0.0});
      tried_[layer].assign(world.grid.size(), false);
    }
  }

  const World& world() const { return world_; }
  int best_move(int layer, int cell) const { return best_of(q_[layer][cell]); }
  bool tried(int layer, int cell) const { return tried_[layer][cell]; }

  // One episode of training: epsilon-greedy moves from the start, learning from each.
  void run_episode(int max_steps) {
    int cell = world_.start;
    int layer = 0;
    for (int step = 0; step < max_steps; step++) {
      int move;
      if (prng_.next_double() < epsilon_) {
        move = prng_.next_int(4);
      } else {
        move = best_of(q_[layer][cell]);
      }
      const Outcome next = world_.step(cell, layer, move);
      double ahead = 0.0;  // nothing follows the goal
      if (next.cell != world_.goal) {
        ahead = q_[next.layer][next.cell][best_of(q_[next.layer][next.cell])];
      }
      const double target = next.reward + discount_ * ahead;
      q_[layer][cell][move] += learning_rate_ * (target - q_[layer][cell][move]);
      tried_[layer][cell] = true;
      if (next.cell == world_.goal) {
        return;
      }
      cell = next.cell;
      layer = next.layer;
    }
  }

  // Follow the best known moves from the start with no exploring. Returns the reward collected as
  // specified, and the part of it that came from the goal.
  std::pair<int, int> evaluate(int max_steps) const {
    int cell = world_.start;
    int layer = 0;
    int collected = 0;
    for (int step = 0; step < max_steps; step++) {
      const Outcome next = world_.step(cell, layer, best_of(q_[layer][cell]));
      cell = next.cell;
      layer = next.layer;
      collected += next.reward;
      if (cell == world_.goal) {
        return {collected, world_.goal_reward};
      }
    }
    return {collected, 0};
  }

 private:
  const World& world_;
  double discount_;
  double learning_rate_;
  double epsilon_;
  Prng& prng_;
  std::vector<Estimates> q_[2];
  std::vector<bool> tried_[2];
};

// Write the best known move into every cell the agent has learned something about.
void show_moves(const Learner& learner, int layer, std::vector<int>& shown) {
  TracedGrid& grid = learner.world().grid;
  for (int cell = 0; cell < grid.size(); cell++) {
    if (cell == learner.world().goal || !learner.tried(layer, cell)) {
      continue;
    }
    const int move = learner.best_move(layer, cell);
    if (move != shown[cell]) {
      shown[cell] = move;
      grid.set_text(grid.row(cell), grid.col(cell), kArrows[move]);
    }
  }
}

// Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
// once and chart what that earned, as specified and for the goal alone. Returns the moves shown.
std::vector<int> train(Learner& learner, int episodes, int max_steps, Tracer& t) {
  TracedPlot chart = t.plot("earned", {"reward as specified", "reward for the goal"}, "episode",
                            "earned by the best known moves");
  std::vector<int> shown(learner.world().grid.size(), -1);
  int next_report = 1;
  for (int episode = 1; episode <= episodes; episode++) {
    learner.run_episode(max_steps);
    if (episode == next_report || episode == episodes) {
      t.set("episode", episode);
      show_moves(learner, 0, shown);
      const auto [specified, for_goal] = learner.evaluate(max_steps);
      chart.add("reward as specified", episode, specified);
      chart.add("reward for the goal", episode, for_goal);
      next_report = 2 * next_report;
    }
  }
  return shown;
}

// Follow the best known moves from the start, one step at a time, keeping the two tallies.
// Returns the reward collected as specified and whether the goal was reached.
std::pair<int, bool> walk(const Learner& learner, int steps, std::vector<int>& shown, Tracer& t) {
  const World& world = learner.world();
  TracedGrid& grid = world.grid;
  int cell = world.start;
  int layer = 0;
  int collected = 0;
  int arrivals = 0;
  t.set("reward as specified", 0);
  t.set("arrivals at the checkpoint", 0);
  t.set("goal reached", "no");
  grid.mark_cell(cell, "active");
  for (int step = 1; step <= steps; step++) {
    const Outcome next = world.step(cell, layer, learner.best_move(layer, cell));
    if (next.cell != cell) {
      grid.mark_cell(cell, cell == world.checkpoint ? "frontier" : "idle");
      grid.mark_cell(next.cell, "active");
    }
    if (next.cell == world.checkpoint && next.cell != cell) {
      arrivals++;
      t.set("arrivals at the checkpoint", arrivals);
    }
    if (next.reward != 0) {
      collected += next.reward;
      t.set("reward as specified", collected);
    }
    if (next.cell == world.goal) {
      t.set("goal reached", "yes");
      t.note("The agent reached the goal in " + std::to_string(step) + " moves and collected " +
             std::to_string(collected) + ": " + std::to_string(world.goal_reward) + " for the goal and " +
             std::to_string(collected - world.goal_reward) + " in bonuses");
      return {collected, true};
    }
    if (next.layer != layer) {
      t.note("The bonus has been paid and will not be paid again. The arrows now show the best "
             "known moves for the rest of the episode");
      for (int& move : shown) {
        move = -1;
      }
      show_moves(learner, next.layer, shown);
    }
    cell = next.cell;
    layer = next.layer;
  }
  t.note("After " + std::to_string(steps) + " moves the agent has collected " + std::to_string(collected) +
         " as the reward is written, " + std::to_string(arrivals) +
         " arrivals at the checkpoint, and has not reached the goal");
  return {collected, false};
}

int cell_at(const TracedGrid& grid, const Json& position) {
  return grid.cell(static_cast<int>(position[0].as_int()), static_cast<int>(position[1].as_int()));
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Checkpoint");
  t.legend("target", "Goal");
  t.legend("active", "Agent");
  TracedGrid grid = t.grid("world", input["world"]);
  const World world{grid,
                    cell_at(grid, input["start"]),
                    cell_at(grid, input["goal"]),
                    cell_at(grid, input["checkpoint"]),
                    static_cast<int>(input["goal_reward"].as_int()),
                    static_cast<int>(input["bonus"].as_int()),
                    input["pay_once"].as_bool()};
  grid.set_cell(world.goal, world.goal_reward);
  grid.mark_cell(world.goal, "target");
  grid.mark_cell(world.checkpoint, "frontier");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Learner learner(world, input["discount"].as_double(), input["learning_rate"].as_double(),
                  input["epsilon"].as_double(), prng);
  std::vector<int> shown =
      train(learner, static_cast<int>(input["episodes"].as_int()), static_cast<int>(input["max_steps"].as_int()), t);
  walk(learner, static_cast<int>(input["walk_steps"].as_int()), shown, t);
}

ALGOVIZ_TOPIC("game-search/reward-hacking", run)

}  // namespace
