// Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.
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

using Estimates = std::array<double, 4>;

// A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.
int hundredths(double value) {
  if (value < 0) {
    return -static_cast<int>(-value * 100.0 + 0.5);
  }
  return static_cast<int>(value * 100.0 + 0.5);
}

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

// An agent in a grid world, and its estimate of every move in every cell.
//
// Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
// move earns the step reward and always succeeds, except that a move into a wall or off the
// grid leaves the agent where it is.
class QLearning {
 public:
  QLearning(TracedGrid& world, int start, int goal, int pit, double step_reward, double discount,
            double learning_rate, double epsilon, Prng& prng, Tracer& t)
      : world_(world),
        start_(start),
        goal_(goal),
        pit_(pit),
        step_reward_(step_reward),
        discount_(discount),
        learning_rate_(learning_rate),
        epsilon_(epsilon),
        prng_(prng),
        t_(t),
        q_(world.size(), Estimates{0.0, 0.0, 0.0, 0.0}),
        tried_(world.size(), std::array<bool, 4>{false, false, false, false}),
        row_of_(world.size(), -1),
        table_(t.table("q", choices(), kArrows)) {
    world_.set_cell(goal, 100);
    world_.mark_cell(goal, "target");
    world_.set_cell(pit, -100);
    world_.mark_cell(pit, "rejected");
  }

  // Run the episodes. The first is shown move by move, the rest only by what they changed.
  //
  // The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
  // The chart shows the average length of the episodes since the previous point.
  void learn(int episodes, int max_steps) {
    TracedPlot chart = t_.plot("length", {"steps"}, "episode", "steps per episode");
    std::vector<Estimates> shown = q_;
    std::vector<std::array<bool, 4>> shown_tried = tried_;
    int next_report = 1;
    int steps = 0;
    int since = 0;
    t_.set("episode", 1);
    for (int episode = 1; episode <= episodes; episode++) {
      steps += run_episode(max_steps);
      since++;
      if (episode != next_report && episode != episodes) {
        continue;
      }
      if (episode > 1) {
        t_.resume();
        t_.set("episode", episode);
        show_changes(shown, shown_tried);
      }
      chart.add("steps", episode, static_cast<double>(steps) / since);
      if (episode == episodes) {
        break;
      }
      if (episode == 1) {
        t_.note("Later episodes repeat exactly these steps. From here on the tables are "
                "brought up to date after episodes 2, 4, 8 and so on");
      }
      shown = q_;
      shown_tried = tried_;
      next_report = 2 * next_report;
      steps = 0;
      since = 0;
      t_.pause();  // the episodes up to the next report run, but their steps are not recorded
    }
  }

  // Follow the best known move from the start until an exit. Returns the cells passed through.
  std::vector<int> greedy_path() {
    std::vector<int> path = {start_};
    std::vector<bool> on_path(world_.size(), false);
    int cell = start_;
    while (cell != goal_ && cell != pit_) {
      on_path[cell] = true;
      world_.mark_cell(cell, "path");
      const int move = best_of(q_[cell]);
      table_.mark(row_of_[cell], move, "path");
      cell = after(cell, move);
      if (on_path[cell]) {
        t_.note("The best known moves from the start never reach an exit: not enough has been learned yet");
        return path;
      }
      path.push_back(cell);
    }
    const std::string steps = std::to_string(path.size() - 1);
    if (cell == goal_) {
      t_.note("The best known moves from the start reach the goal in " + steps + " steps");
    } else {
      t_.note("The best known moves from the start end in the pit after " + steps + " steps");
    }
    return path;
  }

 private:
  // The table has a row for every cell in which the agent has a choice to make.
  std::vector<std::string> choices() {
    std::vector<std::string> labels;
    for (int cell = 0; cell < world_.size(); cell++) {
      if (cell != goal_ && cell != pit_ && !world_.is_wall(world_.row(cell), world_.col(cell))) {
        row_of_[cell] = static_cast<int>(labels.size());
        labels.push_back(std::to_string(world_.row(cell)) + "," + std::to_string(world_.col(cell)));
      }
    }
    return labels;
  }

  // The cell a move leads to: the same cell when a wall or the edge is in the way.
  int after(int cell, int move) const {
    const int r = world_.row(cell) + kRowStep[move];
    const int c = world_.col(cell) + kColStep[move];
    if (r < 0 || r >= world_.rows() || c < 0 || c >= world_.cols() || world_.is_wall(r, c)) {
      return cell;
    }
    return world_.cell(r, c);
  }

  // What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move.
  double worth(int cell) const {
    if (cell == goal_) {
      return 1.0;
    }
    if (cell == pit_) {
      return -1.0;
    }
    return q_[cell][best_of(q_[cell])];
  }

  // Mostly the best move known so far, but now and then a random one, so that every move gets tried.
  int choose(int cell) {
    if (prng_.next_double() < epsilon_) {
      t_.note("A random move this time, to explore");
      return prng_.next_int(4);
    }
    return best_of(q_[cell]);
  }

  // Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken.
  int run_episode(int max_steps) {
    int cell = start_;
    world_.mark_cell(cell, "active");
    int steps = 0;
    while (cell != goal_ && cell != pit_ && steps < max_steps) {
      const int move = choose(cell);
      table_.mark(row_of_[cell], move, "active");
      const int arrived = after(cell, move);
      if (arrived != cell) {
        world_.mark_cell(cell, "idle");
        if (arrived != goal_ && arrived != pit_) {
          world_.mark_cell(arrived, "active");
        }
      }
      steps++;

      // What the move turned out to be worth: its reward, and the discounted worth of where it led.
      const double target = step_reward_ + discount_ * worth(arrived);
      t_.set("target", hundredths(target));
      const int before = hundredths(worth(cell));
      // Move the estimate part of the way from what it was towards the target.
      q_[cell][move] += learning_rate_ * (target - q_[cell][move]);
      tried_[cell][move] = true;
      table_.set(row_of_[cell], move, hundredths(q_[cell][move]));
      if (hundredths(worth(cell)) != before) {
        world_.set_cell(cell, hundredths(worth(cell)));
      }
      table_.mark(row_of_[cell], move, "idle");
      cell = arrived;
    }
    if (cell != goal_ && cell != pit_) {
      world_.mark_cell(cell, "idle");
    }
    t_.set("target", nullptr);
    return steps;
  }

  // Bring both tables up to date, given the estimates they showed last.
  void show_changes(const std::vector<Estimates>& shown, const std::vector<std::array<bool, 4>>& shown_tried) {
    for (int cell = 0; cell < world_.size(); cell++) {
      if (row_of_[cell] == -1) {
        continue;
      }
      for (int move = 0; move < 4; move++) {
        const bool changed = hundredths(q_[cell][move]) != hundredths(shown[cell][move]);
        if (tried_[cell][move] && (changed || !shown_tried[cell][move])) {
          table_.set(row_of_[cell], move, hundredths(q_[cell][move]));
        }
      }
      if (hundredths(worth(cell)) != hundredths(shown[cell][best_of(shown[cell])])) {
        world_.set_cell(cell, hundredths(worth(cell)));
      }
    }
  }

  TracedGrid& world_;
  int start_;
  int goal_;
  int pit_;
  double step_reward_;
  double discount_;
  double learning_rate_;
  double epsilon_;
  Prng& prng_;
  Tracer& t_;
  std::vector<Estimates> q_;
  std::vector<std::array<bool, 4>> tried_;
  std::vector<int> row_of_;
  TracedGrid table_;
};

int cell_at(const TracedGrid& world, const Json& position) {
  return world.cell(static_cast<int>(position[0].as_int()), static_cast<int>(position[1].as_int()));
}

void run(const Json& input, Tracer& t) {
  TracedGrid world = t.grid("world", input["world"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  QLearning agent(world, cell_at(world, input["start"]), cell_at(world, input["goal"]), cell_at(world, input["pit"]),
                  input["step_reward"].as_double(), input["discount"].as_double(),
                  input["learning_rate"].as_double(), input["epsilon"].as_double(), prng, t);
  agent.learn(static_cast<int>(input["episodes"].as_int()), static_cast<int>(input["max_steps"].as_int()));
  agent.greedy_path();
}

ALGOVIZ_TOPIC("game-search/q-learning", run)

}  // namespace
