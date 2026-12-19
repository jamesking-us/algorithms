// One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
// together. After every single move the critic compares what it expected with the reward received plus what
// it expects from the next state; that difference, the temporal-difference error, corrects the critic and
// tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
// episode and uses the whole return, is included for comparison.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::array<const char*, 4> ARROWS = {"↑", "→", "↓", "←"};  // the four moves, in the order of the preferences
constexpr std::array<int, 4> ROW_STEP = {-1, 0, 1, 0};
constexpr std::array<int, 4> COL_STEP = {0, 1, 0, -1};

using Moves = std::array<double, 4>;

// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
Moves softmax(const Moves& preferences) {
  double top = preferences[0];
  for (double value : preferences) {
    if (value > top) {
      top = value;
    }
  }
  Moves weights{};
  double total = 0.0;
  for (std::size_t move = 0; move < 4; move++) {
    weights[move] = fmath::exp(preferences[move] - top);
    total += weights[move];
  }
  for (std::size_t move = 0; move < 4; move++) {
    weights[move] = weights[move] / total;
  }
  return weights;
}

// The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
int sample(const Moves& probabilities, double u) {
  double edge = 0.0;
  for (int move = 0; move < 3; move++) {
    edge += probabilities[static_cast<std::size_t>(move)];
    if (u < edge) {
      return move;
    }
  }
  return 3;
}

// The position of the largest value, the first of them if several are equal.
int best_of(const Moves& values) {
  int best = 0;
  for (int move = 1; move < 4; move++) {
    if (values[static_cast<std::size_t>(move)] > values[static_cast<std::size_t>(best)]) {
      best = move;
    }
  }
  return best;
}

// A value rounded to two decimal places, for showing.
double two_places(double value) {
  if (value < 0) {
    return -static_cast<int>(-value * 100.0 + 0.5) / 100.0;
  }
  return static_cast<int>(value * 100.0 + 0.5) / 100.0;
}

class Display;

// An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
// reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.
//
// The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
// The critic is a table with one number per cell: the return it expects from there on.
class Agent {
 public:
  Agent(const TracedGrid& world, int start, int goal, double step_reward, double discount, double actor_rate,
        double critic_rate, std::uint64_t seed)
      : start(start),
        goal(goal),
        preference(static_cast<std::size_t>(world.size()), Moves{}),
        value(static_cast<std::size_t>(world.size()), 0.0),
        world_(world),
        step_reward_(step_reward),
        discount_(discount),
        actor_rate_(actor_rate),
        critic_rate_(critic_rate),
        prng_(seed) {}

  // The cell a move leads to: the same cell when a wall or the edge is in the way.
  int after(int cell, int move) const {
    const int r = world_.row(cell) + ROW_STEP[static_cast<std::size_t>(move)];
    const int c = world_.col(cell) + COL_STEP[static_cast<std::size_t>(move)];
    if (r < 0 || r >= world_.rows() || c < 0 || c >= world_.cols() || world_.is_wall(r, c)) {
      return cell;
    }
    return world_.cell(r, c);
  }

  // Move the preferences of a cell along the gradient of log(probability of the move made),
  // scaled by a signal that says how good the move turned out to be.
  void reinforce(int cell, int move, double signal) {
    Moves& preferences = preference[static_cast<std::size_t>(cell)];
    const Moves probabilities = softmax(preferences);
    for (int other = 0; other < 4; other++) {
      // d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
      const double gradient = (other == move ? 1.0 : 0.0) - probabilities[static_cast<std::size_t>(other)];
      preferences[static_cast<std::size_t>(other)] += actor_rate_ * signal * gradient;
    }
  }

  // One episode in which both tables are updated after every move. Returns the episode's return.
  double actor_critic_episode(int max_steps, Display* watcher);

  // One episode of REINFORCE: walk to the end first, then update every move made by the return
  // that followed it. Returns the episode's return.
  double reinforce_episode(int max_steps, Display* watcher);

  int start;
  int goal;
  std::vector<Moves> preference;
  std::vector<double> value;  // the critic; the goal's entry stays 0

 private:
  const TracedGrid& world_;
  double step_reward_;
  double discount_;
  double actor_rate_;
  double critic_rate_;
  Prng prng_;
};

// The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values.
class Display {
 public:
  Display(Agent& agent, TracedGrid& world, TracedGrid* critic, Tracer& t)
      : world(world), agent_(agent), critic_(critic), t_(t), arrow_(static_cast<std::size_t>(world.size()), -1), at_(agent.start) {}

  // One move of the episode that is shown in full: where the agent went and, for actor-critic,
  // the error the critic found and the value it corrected.
  void moved(int cell, int arrived, double error) {
    if (critic_ != nullptr) {
      t_.set("TD error", two_places(error));
      critic_->set_real(world.row(cell), world.col(cell), two_places(agent_.value[static_cast<std::size_t>(cell)]));
    }
    if (arrived != cell) {
      world.mark_cell(cell, "idle");
      world.mark_cell(arrived, arrived == agent_.goal ? "target" : "active");
      at_ = arrived;
    }
  }

  // Take the agent off the grid when the episode shown in full is over.
  void clear_walk() {
    if (at_ != agent_.goal) {
      world.mark_cell(at_, "idle");
    }
    if (critic_ != nullptr) {
      t_.set("TD error", Json());
    }
  }

  void show() {
    for (int cell = 0; cell < world.size(); cell++) {
      const int r = world.row(cell);
      const int c = world.col(cell);
      if (world.is_wall(r, c) || cell == agent_.goal) {
        continue;
      }
      const int likeliest = best_of(softmax(agent_.preference[static_cast<std::size_t>(cell)]));
      if (likeliest != arrow_[static_cast<std::size_t>(cell)]) {
        arrow_[static_cast<std::size_t>(cell)] = likeliest;
        world.set_text(r, c, ARROWS[static_cast<std::size_t>(likeliest)]);
      }
      if (critic_ != nullptr) {
        critic_->set_real(r, c, two_places(agent_.value[static_cast<std::size_t>(cell)]));
      }
    }
  }

  TracedGrid& world;

 private:
  Agent& agent_;
  TracedGrid* critic_;
  Tracer& t_;
  std::vector<int> arrow_;
  int at_;  // where the agent is in the episode that is shown in full
};

double Agent::actor_critic_episode(int max_steps, Display* watcher) {
  int cell = start;
  double total = 0.0;
  int steps = 0;
  while (cell != goal && steps < max_steps) {
    const Moves probabilities = softmax(preference[static_cast<std::size_t>(cell)]);
    const double u = prng_.next_double();
    const int move = sample(probabilities, u);
    const int arrived = after(cell, move);
    // The temporal-difference error: the reward plus what the critic expects next, less what it expected.
    const double error =
        step_reward_ + discount_ * value[static_cast<std::size_t>(arrived)] - value[static_cast<std::size_t>(cell)];
    value[static_cast<std::size_t>(cell)] += critic_rate_ * error;
    reinforce(cell, move, error);
    total += step_reward_;
    steps++;
    if (watcher != nullptr) {
      watcher->moved(cell, arrived, error);
    }
    cell = arrived;
  }
  return total;
}

double Agent::reinforce_episode(int max_steps, Display* watcher) {
  std::vector<int> cells;
  std::vector<int> moves;
  int cell = start;
  while (cell != goal && static_cast<int>(moves.size()) < max_steps) {
    const Moves probabilities = softmax(preference[static_cast<std::size_t>(cell)]);
    const double u = prng_.next_double();
    const int move = sample(probabilities, u);
    const int arrived = after(cell, move);
    cells.push_back(cell);
    moves.push_back(move);
    if (watcher != nullptr) {
      watcher->moved(cell, arrived, 0.0);
    }
    cell = arrived;
  }
  double after_step = 0.0;
  std::vector<double> returns(moves.size(), 0.0);
  for (std::size_t step = moves.size(); step-- > 0;) {
    after_step = step_reward_ + discount_ * after_step;
    returns[step] = after_step;
  }
  for (std::size_t step = 0; step < moves.size(); step++) {
    reinforce(cells[step], moves[step], returns[step]);
  }
  return step_reward_ * static_cast<double>(moves.size());
}

// Run the episodes and chart the average return of every `chart_every` of them. With a display, the
// first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
void train(Agent& agent, const std::string& method, int episodes, int max_steps, int chart_every, TracedPlot& chart,
           Display* display, Tracer& t) {
  double total = 0.0;
  int next_report = 1;
  if (display != nullptr) {
    display->show();
    t.set("episode", 1);
  }
  for (int episode = 1; episode <= episodes; episode++) {
    Display* watcher = episode == 1 ? display : nullptr;
    if (watcher != nullptr) {
      display->world.mark_cell(agent.start, "active");
    }
    if (method == "actor-critic") {
      total += agent.actor_critic_episode(max_steps, watcher);
    } else {
      total += agent.reinforce_episode(max_steps, watcher);
    }
    if (episode % chart_every == 0) {
      const double average = total / chart_every;
      chart.add(method, episode, average);
      total = 0.0;
    }
    if (display != nullptr && (episode == next_report || episode == episodes)) {
      t.set("episode", episode);
      display->show();
      if (episode == 1) {
        display->clear_walk();
      }
      if (episode == 1 && episodes > 1) {
        t.note("Later episodes repeat exactly this. From here on the tables are brought up to date after episodes 4, "
               "16, 64 and so on");
      }
      next_report = 4 * next_report;
    }
  }
}

// Follow the likeliest move from the start. Returns the number of steps to the goal, or -1 if
// the moves go round in a circle.
int likeliest_path(const Agent& agent, TracedGrid& world, Tracer& t) {
  std::vector<bool> on_path(static_cast<std::size_t>(world.size()), false);
  int cell = agent.start;
  int steps = 0;
  while (cell != agent.goal) {
    on_path[static_cast<std::size_t>(cell)] = true;
    world.mark_cell(cell, "path");
    cell = agent.after(cell, best_of(softmax(agent.preference[static_cast<std::size_t>(cell)])));
    if (on_path[static_cast<std::size_t>(cell)]) {
      t.note("The likeliest moves from the start never reach the goal");
      return -1;
    }
    steps++;
  }
  t.note("The likeliest moves from the start reach the goal in " + std::to_string(steps) + " steps");
  return steps;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Agent");
  t.legend("target", "Goal");
  t.legend("path", "Likeliest moves");
  std::vector<std::string> methods;
  for (const Json& method : input["methods"].as_array()) {
    methods.push_back(method.as_string());
  }
  TracedGrid world = t.grid("policy", input["world"]);
  const int start = world.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  const int goal = world.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  world.mark_cell(goal, "target");
  std::optional<TracedGrid> critic;
  if (methods.back() == "actor-critic") {
    critic.emplace(t.grid("critic", input["world"]));
    critic->mark_cell(goal, "target");
  }
  TracedPlot chart = t.plot("return", methods, "episode", "return per episode");
  for (std::size_t k = 0; k < methods.size(); k++) {
    // Every method starts from the same seed. Only the last one listed is shown in the grids.
    Agent agent(world, start, goal, input["step_reward"].as_double(), input["discount"].as_double(),
                input["actor_rate"].as_double(), input["critic_rate"].as_double(),
                static_cast<std::uint64_t>(input["seed"].as_int()));
    const bool last = k == methods.size() - 1;
    Display display(agent, world, critic ? &*critic : nullptr, t);
    train(agent, methods[k], static_cast<int>(input["episodes"].as_int()), static_cast<int>(input["max_steps"].as_int()),
          static_cast<int>(input["chart_every"].as_int()), chart, last ? &display : nullptr, t);
    if (last) {
      likeliest_path(agent, world, t);
    }
  }
}

ALGOVIZ_TOPIC("game-search/actor-critic", run)

}  // namespace
