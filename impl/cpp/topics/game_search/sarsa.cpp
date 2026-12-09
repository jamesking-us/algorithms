// SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The four moves, in the order of the table's columns.
const std::vector<std::string> kArrows = {"↑", "→", "↓", "←"};
const int kRowStep[4] = {-1, 0, 1, 0};
const int kColStep[4] = {0, 1, 0, -1};
const double kStepReward = -1.0;    // every move costs one
const double kCliffReward = -100.0;  // and stepping off the cliff a hundred, and back to the start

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

// An agent on a grid world with a cliff, and its estimate of every move in every cell.
//
// Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
// costs 100 and puts it back at the start. An episode ends at the goal.
class Sarsa {
 public:
  Sarsa(TracedGrid& world, int start, int goal, std::vector<bool> cliff, double discount, double learning_rate,
        double epsilon, Prng& prng, Tracer& t)
      : world_(world),
        start_(start),
        goal_(goal),
        cliff_(std::move(cliff)),
        discount_(discount),
        learning_rate_(learning_rate),
        epsilon_(epsilon),
        prng_(prng),
        t_(t),
        q_(world.size(), Estimates{0.0, 0.0, 0.0, 0.0}),
        row_of_(world.size(), -1),
        table_(t.table("q", choices(), kArrows)) {
    for (int cell = 0; cell < world_.size(); cell++) {
      if (cliff_[cell]) {
        world_.set_cell(cell, -100);
        world_.mark_cell(cell, "rejected");
      }
    }
    world_.mark_cell(goal_, "target");
  }

  // Run the episodes. The first `shown_steps` moves are shown one by one, the rest only by what they changed.
  //
  // The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
  // chart shows the average reward of every ten episodes.
  void learn(int episodes, int max_steps, int shown_steps) {
    TracedPlot chart = t_.plot("reward", {"reward"}, "episode", "reward per episode");
    std::vector<Estimates> shown = q_;
    int next_report = 1;
    double total = 0.0;
    t_.set("episode", 1);
    for (int episode = 1; episode <= episodes; episode++) {
      total += run_episode(max_steps, shown_steps);
      t_.resume();
      if (episode % 10 == 0) {
        chart.add("reward", episode, total / 10);
        total = 0.0;
      }
      if (episode == next_report || episode == episodes) {
        t_.set("episode", episode);
        show_changes(shown);
        shown = q_;
        if (episode == 1) {
          t_.note("From here on the tables are brought up to date after episodes 8 and 64 and at the end");
        }
        next_report = 8 * next_report;
      }
      t_.pause();  // the next episode runs, but its steps are not recorded
    }
    t_.resume();
  }

  // Follow the best known move from the start until the goal. Returns the cells passed through.
  std::vector<int> greedy_path() {
    std::vector<int> path = {start_};
    std::vector<bool> on_path(world_.size(), false);
    int cell = start_;
    while (cell != goal_) {
      on_path[cell] = true;
      world_.mark_cell(cell, "path");
      const int move = best_of(q_[cell]);
      table_.mark(row_of_[cell], move, "path");
      cell = after(cell, move);
      if (cliff_[cell]) {
        t_.note("The best known moves from the start lead over the cliff: not enough has been learned yet");
        return path;
      }
      if (on_path[cell]) {
        t_.note("The best known moves from the start go round in a circle: not enough has been learned yet");
        return path;
      }
      path.push_back(cell);
    }
    t_.note("The best known moves from the start reach the goal in " + std::to_string(path.size() - 1) + " steps");
    return path;
  }

 private:
  // The table has a row for every cell in which the agent has a choice to make.
  std::vector<std::string> choices() {
    std::vector<std::string> labels;
    for (int cell = 0; cell < world_.size(); cell++) {
      if (cell != goal_ && !cliff_[cell]) {
        row_of_[cell] = static_cast<int>(labels.size());
        labels.push_back(std::to_string(world_.row(cell)) + "," + std::to_string(world_.col(cell)));
      }
    }
    return labels;
  }

  // The cell a move leads to: the same cell when the edge is in the way.
  int after(int cell, int move) const {
    const int r = world_.row(cell) + kRowStep[move];
    const int c = world_.col(cell) + kColStep[move];
    if (r < 0 || r >= world_.rows() || c < 0 || c >= world_.cols()) {
      return cell;
    }
    return world_.cell(r, c);
  }

  // Epsilon-greedy: mostly the best move known so far, but now and then a random one.
  int choose(int cell) {
    if (prng_.next_double() < epsilon_) {
      t_.note("A random move this time, to explore");
      return prng_.next_int(4);
    }
    return best_of(q_[cell]);
  }

  // Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.
  //
  // Only the first `shown_steps` moves are recorded.
  double run_episode(int max_steps, int shown_steps) {
    int cell = start_;
    world_.mark_cell(cell, "active");
    int move = choose(cell);
    double total = 0.0;
    int steps = 0;
    while (cell != goal_ && steps < max_steps) {
      if (steps == shown_steps) {
        world_.mark_cell(cell, "idle");
        t_.note("The rest of this episode runs without being shown");
        t_.pause();
      }
      table_.mark(row_of_[cell], move, "active");
      int arrived = after(cell, move);
      double reward = kStepReward;
      if (cliff_[arrived]) {
        reward = kCliffReward;
        t_.note("Over the edge of the cliff: -100, and back to the start");
        arrived = start_;
      }
      total += reward;
      steps++;
      if (arrived != cell) {
        world_.mark_cell(cell, "idle");
        if (arrived != goal_) {
          world_.mark_cell(arrived, "active");
        }
      }

      // The next move is chosen now, by the same exploring rule, and the update looks at it:
      // state, action, reward, state, action.
      int following = 0;
      double ahead = 0.0;
      if (arrived != goal_) {
        following = choose(arrived);
        ahead = q_[arrived][following];
      }
      const double target = reward + discount_ * ahead;
      const double before = q_[cell][best_of(q_[cell])];
      q_[cell][move] += learning_rate_ * (target - q_[cell][move]);
      table_.set_real(row_of_[cell], move, q_[cell][move]);
      if (q_[cell][best_of(q_[cell])] != before) {
        world_.set_real(world_.row(cell), world_.col(cell), q_[cell][best_of(q_[cell])]);
      }
      table_.mark(row_of_[cell], move, "idle");
      cell = arrived;
      move = following;
    }
    if (cell != goal_) {
      world_.mark_cell(cell, "idle");
    }
    return total;
  }

  // Bring both tables up to date, given the estimates they showed last.
  void show_changes(const std::vector<Estimates>& shown) {
    for (int cell = 0; cell < world_.size(); cell++) {
      if (row_of_[cell] == -1) {
        continue;
      }
      for (int move = 0; move < 4; move++) {
        if (q_[cell][move] != shown[cell][move]) {
          table_.set_real(row_of_[cell], move, q_[cell][move]);
        }
      }
      const double worth = q_[cell][best_of(q_[cell])];
      if (worth != shown[cell][best_of(shown[cell])]) {
        world_.set_real(world_.row(cell), world_.col(cell), worth);
      }
    }
  }

  TracedGrid& world_;
  int start_;
  int goal_;
  std::vector<bool> cliff_;
  double discount_;
  double learning_rate_;
  double epsilon_;
  Prng& prng_;
  Tracer& t_;
  std::vector<Estimates> q_;
  std::vector<int> row_of_;
  TracedGrid table_;
};

int cell_at(const TracedGrid& world, const Json& position) {
  return world.cell(static_cast<int>(position[0].as_int()), static_cast<int>(position[1].as_int()));
}

void run(const Json& input, Tracer& t) {
  TracedGrid world = t.grid("world", input["world"]);
  std::vector<bool> cliff(world.size(), false);
  for (const Json& place : input["cliff"].as_array()) {
    cliff[cell_at(world, place)] = true;
  }
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Sarsa agent(world, cell_at(world, input["start"]), cell_at(world, input["goal"]), cliff,
              input["discount"].as_double(), input["learning_rate"].as_double(), input["epsilon"].as_double(), prng,
              t);
  agent.learn(static_cast<int>(input["episodes"].as_int()), static_cast<int>(input["max_steps"].as_int()),
              static_cast<int>(input["shown_steps"].as_int()));
  agent.greedy_path();
}

ALGOVIZ_TOPIC("game-search/sarsa", run)

}  // namespace
