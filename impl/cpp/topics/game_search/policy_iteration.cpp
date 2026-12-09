// Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> kArrows = {"↑", "→", "↓", "←"};  // the four moves, in the order neighbours are listed
const int kRowStep[4] = {-1, 0, 1, 0};
const int kColStep[4] = {0, 1, 0, -1};

// The open cells of a map as the states of a graph, with an arrow to each open cell next door.
class GridWorld {
 public:
  explicit GridWorld(const Json& cells)
      : rows_(static_cast<int>(cells.size())), cols_(static_cast<int>(cells[0].as_string().size())) {
    state.assign(rows_, std::vector<int>(cols_, -1));
    for (int r = 0; r < rows_; r++) {
      for (int c = 0; c < cols_; c++) {
        if (cells[r].as_string()[c] != '#') {
          state[r][c] = static_cast<int>(row_.size());
          row_.push_back(r);
          col_.push_back(c);
        }
      }
    }
  }

  std::vector<std::vector<int>> state;  // the state of each open cell

  // The state one move away, or -1 if a wall or the edge is in the way.
  int next_to(int s, int move) const {
    const int r = row_[s] + kRowStep[move];
    const int c = col_[s] + kColStep[move];
    if (r < 0 || r >= rows_ || c < 0 || c >= cols_) {
      return -1;
    }
    return state[r][c];
  }

  // States where the cells are; the exits have no way out.
  Json drawing(int goal, int pit) const {
    Json::Array nodes;
    Json::Array edges;
    for (int s = 0; s < static_cast<int>(row_.size()); s++) {
      const double x = (col_[s] + 0.5) / cols_;
      const double y = (row_[s] + 0.5) / rows_;
      const std::string label = std::to_string(row_[s]) + "," + std::to_string(col_[s]);
      nodes.push_back(Json(Json::Object{{"label", label}, {"x", x}, {"y", y}}));
      if (s != goal && s != pit) {
        for (int move = 0; move < 4; move++) {
          if (next_to(s, move) != -1) {
            edges.push_back(Json(Json::Array{s, next_to(s, move)}));
          }
        }
      }
    }
    return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
  }

 private:
  int rows_;
  int cols_;
  std::vector<int> row_;
  std::vector<int> col_;
};

// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
// other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
class PolicyIteration {
 public:
  PolicyIteration(const GridWorld& world, TracedGraph& graph, int goal, int pit, double step_reward, double discount,
                  Tracer& t)
      : world_(world),
        graph_(graph),
        goal_(goal),
        pit_(pit),
        step_reward_(step_reward),
        discount_(discount),
        t_(t),
        values_(graph.size(), 0.0),
        policy_(graph.size(), -1) {
    values_[goal] = 1.0;
    values_[pit] = -1.0;
  }

  // Alternate evaluation and improvement until no arrow changes. Returns the number of rounds.
  int solve(int first_move, double tolerance, int max_sweeps) {
    first_policy(first_move);
    int rounds = 0;
    while (true) {
      rounds++;
      t_.set("round", rounds);
      const int sweeps = evaluate(tolerance, max_sweeps, rounds == 1);
      if (sweeps == max_sweeps) {
        t_.note("The values of this policy stopped at the limit of " + std::to_string(max_sweeps) +
                " sweeps, still changing");
      } else {
        t_.note("The values of this policy settled after " + std::to_string(sweeps) + " sweeps. Now improve it");
      }
      const int changed = improve();
      if (changed == 0) {
        t_.note("No arrow changed: the policy is optimal after " + std::to_string(rounds) + " rounds");
        return rounds;
      }
      if (changed == 1) {
        t_.note("1 arrow changed; work out what the new policy is worth");
      } else {
        t_.note(std::to_string(changed) + " arrows changed; work out what the new policy is worth");
      }
    }
  }

  // Follow the arrows from the start until the game ends or a state comes round again.
  std::vector<int> follow(int start) {
    std::vector<int> path = {start};
    std::vector<bool> seen(graph_.size(), false);
    int s = start;
    graph_.mark_node(s, "path");
    while (chooses(s) && !seen[s]) {
      seen[s] = true;
      graph_.mark_edge(s, policy_[s], "path");
      s = policy_[s];
      graph_.mark_node(s, "path");
      path.push_back(s);
    }
    const std::string steps = std::to_string(path.size() - 1);
    if (s == goal_) {
      t_.note("From the start the policy reaches the goal in " + steps + " steps");
    } else if (s == pit_) {
      t_.note("From the start the policy walks into the pit after " + steps + " steps: every other way costs more");
    } else {
      t_.note("From the start the policy goes round in a circle: nothing makes an exit worth reaching");
    }
    return path;
  }

 private:
  // Whether the player has a move to choose in this state.
  bool chooses(int s) const { return s != goal_ && s != pit_ && policy_[s] != -1; }

  // Every cell starts with the same move where it can make it, or the next one clockwise that it can.
  void first_policy(int first_move) {
    for (int s = 0; s < graph_.size(); s++) {
      if (s == goal_ || s == pit_) {
        continue;
      }
      for (int turn = 0; turn < 4; turn++) {
        const int target = world_.next_to(s, (first_move + turn) % 4);
        if (target != -1) {
          policy_[s] = target;
          graph_.mark_edge(s, target, "tree");
          break;
        }
      }
    }
  }

  // One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place.
  double sweep() {
    double largest = 0.0;
    for (int s = 0; s < graph_.size(); s++) {
      if (!chooses(s)) {
        continue;
      }
      graph_.mark_node(s, "active");
      const double value = step_reward_ + discount_ * values_[policy_[s]];
      double change = value - values_[s];
      if (change < 0) {
        change = -change;
      }
      largest = std::max(largest, change);
      values_[s] = value;
      graph_.set_value(s, value);
      graph_.mark_node(s, "idle");
    }
    return largest;
  }

  // Find what the current policy is worth from every cell by sweeping until the values settle.
  //
  // With `shown` the first sweep is recorded state by state; the rest only by their result.
  int evaluate(double tolerance, int max_sweeps, bool shown) {
    const std::vector<double> before = values_;
    if (!shown) {
      t_.pause();
    }
    int sweeps = 0;
    while (true) {
      const double change = sweep();
      sweeps++;
      if (sweeps == 1 && shown) {
        t_.note("Later sweeps repeat these steps until no value moves by more than the tolerance");
        t_.pause();
      }
      if (change < tolerance || sweeps == max_sweeps) {
        break;
      }
    }
    t_.resume();
    for (int s = 0; s < graph_.size(); s++) {
      if (values_[s] != before[s]) {
        graph_.set_value(s, values_[s]);  // what the unrecorded sweeps changed
      }
    }
    return sweeps;
  }

  // Point every arrow at the neighbour that is worth most, if it is better than where it points now.
  int improve() {
    int changed = 0;
    for (int s = 0; s < graph_.size(); s++) {
      if (!chooses(s)) {
        continue;
      }
      graph_.mark_node(s, "active");
      int best = policy_[s];
      double best_worth = step_reward_ + discount_ * values_[best];
      for (const int target : graph_.neighbors(s)) {
        const double worth = step_reward_ + discount_ * values_[target];
        if (worth > best_worth) {  // only a strictly better move replaces the current one
          best = target;
          best_worth = worth;
        }
      }
      if (best != policy_[s]) {
        graph_.mark_edge(s, policy_[s], "idle");
        graph_.mark_edge(s, best, "tree");
        policy_[s] = best;
        changed++;
      }
      graph_.mark_node(s, "idle");
    }
    return changed;
  }

  const GridWorld& world_;
  TracedGraph& graph_;
  int goal_;
  int pit_;
  double step_reward_;
  double discount_;
  Tracer& t_;
  std::vector<double> values_;
  std::vector<int> policy_;  // the state each state's arrow leads to; -1 at the exits
};

int state_at(const GridWorld& world, const Json& position) {
  return world.state[static_cast<int>(position[0].as_int())][static_cast<int>(position[1].as_int())];
}

void run(const Json& input, Tracer& t) {
  t.legend("tree", "Policy");
  const GridWorld world(input["world"]["cells"]);
  const int start = state_at(world, input["start"]);
  const int goal = state_at(world, input["goal"]);
  const int pit = state_at(world, input["pit"]);
  TracedGraph graph = t.graph("world", world.drawing(goal, pit));
  graph.set_value(goal, 1.0);
  graph.mark_node(goal, "target");
  graph.set_value(pit, -1.0);
  graph.mark_node(pit, "rejected");
  PolicyIteration solver(world, graph, goal, pit, input["step_reward"].as_double(), input["discount"].as_double(), t);
  const std::string first = input["first_move"].as_string();
  int first_move = 0;
  while (kArrows[first_move] != first) {
    first_move++;
  }
  solver.solve(first_move, input["tolerance"].as_double(), static_cast<int>(input["max_sweeps"].as_int()));
  solver.follow(start);
}

ALGOVIZ_TOPIC("game-search/policy-iteration", run)

}  // namespace
