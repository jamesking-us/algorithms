// Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
// probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
// preference of every move made up or down in proportion to the return that followed it.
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

using Moves = std::array<double, 4>;

// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
Moves softmax(const Moves& preferences) {
  double top = preferences[0];
  for (const double value : preferences) {
    if (value > top) {
      top = value;
    }
  }
  Moves weights{};
  double total = 0.0;
  for (int move = 0; move < 4; move++) {
    weights[move] = fmath::exp(preferences[move] - top);
    total += weights[move];
  }
  for (double& weight : weights) {
    weight /= total;
  }
  return weights;
}

// The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
int sample(const Moves& probabilities, double u) {
  double edge = 0.0;
  for (int move = 0; move < 3; move++) {
    edge += probabilities[move];
    if (u < edge) {
      return move;
    }
  }
  return 3;
}

// The return after each step: its reward plus the discounted return of the rest of the episode.
std::vector<double> returns_of(const std::vector<double>& rewards, double discount) {
  std::vector<double> result(rewards.size(), 0.0);
  double after = 0.0;
  for (int step = static_cast<int>(rewards.size()) - 1; step >= 0; step--) {
    after = rewards[step] + discount * after;
    result[step] = after;
  }
  return result;
}

// A probability as a whole number of percent, rounded to the nearest.
int percent(double probability) { return static_cast<int>(probability * 100.0 + 0.5); }

// A value rounded to two decimal places, for showing.
double two_places(double value) {
  if (value < 0) {
    return -static_cast<int>(-value * 100.0 + 0.5) / 100.0;
  }
  return static_cast<int>(value * 100.0 + 0.5) / 100.0;
}

// The position of the largest value, the first of them if several are equal.
int best_of(const Moves& values) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (values[move] > values[best]) {
      best = move;
    }
  }
  return best;
}

// One walk through the world: the cells stood in, the moves made there and the rewards they earned.
struct Episode {
  std::vector<int> cells;
  std::vector<int> moves;
  std::vector<double> rewards;
};

// An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.
//
// Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
// reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
class Reinforce {
 public:
  Reinforce(TracedGrid& world, int start, int goal, double step_reward, double goal_reward, double discount,
            double learning_rate, bool use_baseline, Prng& prng, Tracer& t)
      : world_(world),
        start_(start),
        goal_(goal),
        step_reward_(step_reward),
        goal_reward_(goal_reward),
        discount_(discount),
        learning_rate_(learning_rate),
        use_baseline_(use_baseline),
        prng_(prng),
        t_(t),
        preference_(world.size(), Moves{0.0, 0.0, 0.0, 0.0}),
        row_of_(world.size(), -1),
        table_(t.table("policy", choices(), kArrows)),
        shown_(world.size(), std::array<int, 4>{-1, -1, -1, -1}),
        shown_arrow_(world.size(), -1) {
    world_.mark_cell(goal, "target");
  }

  // Run the episodes. The first is shown move by move; after that the table is brought up to date after
  // episodes 4, 16, 64 and so on, and the chart gets the average return of every `chart_every` episodes.
  void train(int episodes, int max_steps, int chart_every) {
    TracedPlot chart = t_.plot("return", {"average return"}, "episode", "return per episode");
    show();
    int next_report = 1;
    double total = 0.0;
    t_.set("episode", 1);
    for (int episode = 1; episode <= episodes; episode++) {
      const Episode walked = run_episode(max_steps);
      for (const double reward : walked.rewards) {
        total += reward;
      }
      if (episode == 1) {
        t_.note("The episode ended after " + std::to_string(walked.moves.size()) +
                " moves. Now every move made is pushed up or down by the return that followed it");
      }
      learn_from(walked);
      t_.resume();  // if it was paused: what follows is recorded
      if (episode % chart_every == 0) {
        chart.add("average return", episode, total / chart_every);
        total = 0.0;
      }
      if (episode == next_report || episode == episodes) {
        t_.set("episode", episode);
        if (use_baseline_) {
          t_.set("baseline", two_places(baseline_));
        }
        show();
        if (episode == 1 && episodes > 1) {
          t_.note("Later episodes repeat exactly this. From here on the table is brought up to date "
                  "after episodes 4, 16, 64 and so on");
        }
        next_report = 4 * next_report;
      }
      if (episode < episodes) {
        t_.pause();  // the next episode runs, but its moves are not recorded
      }
    }
  }

  // Follow the likeliest move from the start until the goal. Returns the cells passed through.
  std::vector<int> likeliest_path() {
    std::vector<int> path = {start_};
    std::vector<bool> on_path(world_.size(), false);
    int cell = start_;
    while (cell != goal_) {
      on_path[cell] = true;
      world_.mark_cell(cell, "path");
      const int move = best_of(softmax(preference_[cell]));
      table_.mark(row_of_[cell], move, "path");
      cell = after(cell, move);
      if (on_path[cell]) {
        t_.note("The likeliest moves from the start never reach the goal");
        return path;
      }
      path.push_back(cell);
    }
    t_.note("The likeliest moves from the start reach the goal in " + std::to_string(path.size() - 1) + " steps");
    return path;
  }

 private:
  // The table has a row for every cell in which the agent has a choice to make.
  std::vector<std::string> choices() {
    std::vector<std::string> labels;
    for (int cell = 0; cell < world_.size(); cell++) {
      if (cell != goal_ && !world_.is_wall(world_.row(cell), world_.col(cell))) {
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

  // Walk from the start, sampling every move from the policy, until the goal or the step limit.
  Episode run_episode(int max_steps) {
    Episode walked;
    int cell = start_;
    world_.mark_cell(cell, "active");
    while (cell != goal_ && static_cast<int>(walked.moves.size()) < max_steps) {
      const int move = sample(softmax(preference_[cell]), prng_.next_double());
      const int arrived = after(cell, move);
      walked.cells.push_back(cell);
      walked.moves.push_back(move);
      walked.rewards.push_back(step_reward_ + (arrived == goal_ ? goal_reward_ : 0.0));
      if (arrived != cell) {
        world_.mark_cell(cell, "idle");
        world_.mark_cell(arrived, "active");
      }
      cell = arrived;
    }
    world_.mark_cell(cell, cell == goal_ ? "target" : "idle");
    return walked;
  }

  // The REINFORCE update. For every step of the episode, move the preferences of its cell along the
  // gradient of log(probability of the move made), scaled by the return that followed, less the baseline.
  void learn_from(const Episode& walked) {
    const std::vector<double> returns = returns_of(walked.rewards, discount_);
    const double baseline = use_baseline_ ? baseline_ : 0.0;
    for (std::size_t step = 0; step < walked.moves.size(); step++) {
      const int cell = walked.cells[step];
      const Moves probabilities = softmax(preference_[cell]);
      const double signal = returns[step] - baseline;
      for (int move = 0; move < 4; move++) {
        // d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
        const double gradient = (move == walked.moves[step] ? 1.0 : 0.0) - probabilities[move];
        preference_[cell][move] += learning_rate_ * signal * gradient;
      }
    }
    for (const double value : returns) {
      seen_++;
      baseline_ += (value - baseline_) / seen_;
    }
  }

  // Bring the table of probabilities and the arrows on the grid up to date.
  void show() {
    for (int cell = 0; cell < world_.size(); cell++) {
      if (row_of_[cell] == -1) {
        continue;
      }
      const Moves probabilities = softmax(preference_[cell]);
      for (int move = 0; move < 4; move++) {
        if (percent(probabilities[move]) != shown_[cell][move]) {
          shown_[cell][move] = percent(probabilities[move]);
          table_.set(row_of_[cell], move, shown_[cell][move]);
        }
      }
      const int likeliest = best_of(probabilities);
      if (likeliest != shown_arrow_[cell]) {
        shown_arrow_[cell] = likeliest;
        world_.set_text(world_.row(cell), world_.col(cell), kArrows[likeliest]);
      }
    }
  }

  TracedGrid& world_;
  int start_;
  int goal_;
  double step_reward_;
  double goal_reward_;
  double discount_;
  double learning_rate_;
  bool use_baseline_;
  Prng& prng_;
  Tracer& t_;
  std::vector<Moves> preference_;
  double baseline_ = 0.0;  // the average of the returns seen in earlier episodes
  int seen_ = 0;           // how many returns that average is over
  std::vector<int> row_of_;
  TracedGrid table_;
  std::vector<std::array<int, 4>> shown_;  // the percentages the table shows
  std::vector<int> shown_arrow_;
};

int cell_at(const TracedGrid& world, const Json& position) {
  return world.cell(static_cast<int>(position[0].as_int()), static_cast<int>(position[1].as_int()));
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Agent");
  t.legend("target", "Goal");
  t.legend("path", "Likeliest moves");
  TracedGrid world = t.grid("world", input["world"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Reinforce agent(world, cell_at(world, input["start"]), cell_at(world, input["goal"]),
                  input["step_reward"].as_double(), input["goal_reward"].as_double(), input["discount"].as_double(),
                  input["learning_rate"].as_double(), input["baseline"].as_bool(), prng, t);
  agent.train(static_cast<int>(input["episodes"].as_int()), static_cast<int>(input["max_steps"].as_int()),
              static_cast<int>(input["chart_every"].as_int()));
  agent.likeliest_path();
}

ALGOVIZ_TOPIC("game-search/policy-gradient", run)

}  // namespace
