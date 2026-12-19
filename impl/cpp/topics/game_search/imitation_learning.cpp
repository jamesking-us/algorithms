// Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
// expert does in the states the expert visits and plays that back; a state the expert never showed gets a
// default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
// have done in every state the learner reached, adds those answers to the table and repeats.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::array<const char*, 4> ARROWS = {"↑", "→", "↓", "←"};  // the four moves, in the order they are tried
constexpr std::array<int, 4> ROW_STEP = {-1, 0, 1, 0};
constexpr std::array<int, 4> COL_STEP = {0, 1, 0, -1};
constexpr int DOWN = 2;

// A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
// The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
// of making its move. The expert's own demonstrations never slip.
class World {
 public:
  World(TracedGrid& grid, int start, int goal, double slip, Prng& prng)
      : grid(grid), start(start), goal(goal), slip_(slip), prng_(prng), distance_(static_cast<std::size_t>(grid.size()), -1) {
    // The expert knows the map: it heads for the goal by the shortest way from wherever it is.
    distance_[static_cast<std::size_t>(goal)] = 0;
    std::vector<int> queue{goal};
    std::size_t head = 0;
    while (head < queue.size()) {  // breadth-first search outwards from the goal
      const int cell = queue[head];
      head++;
      for (int move = 0; move < 4; move++) {
        const int beside = after(cell, move);
        if (distance(beside) == -1) {
          distance_[static_cast<std::size_t>(beside)] = distance(cell) + 1;
          queue.push_back(beside);
        }
      }
    }
  }

  // The cell a move leads to: the same cell when a wall or the edge is in the way.
  int after(int cell, int move) const {
    const int r = grid.row(cell) + ROW_STEP[static_cast<std::size_t>(move)];
    const int c = grid.col(cell) + COL_STEP[static_cast<std::size_t>(move)];
    if (r < 0 || r >= grid.rows() || c < 0 || c >= grid.cols() || grid.is_wall(r, c)) {
      return cell;
    }
    return grid.cell(r, c);
  }

  // What the expert would do here: the first move that brings the goal one step closer.
  int expert_move(int cell) const {
    for (int move = 0; move < 4; move++) {
      if (distance(after(cell, move)) < distance(cell)) {
        return move;
      }
    }
    return 0;  // only at the goal, or where the goal cannot be reached
  }

  // The move actually made when the learner intends `move`: now and then it slides down instead.
  int slipped(int move) {
    const double u = prng_.next_double();
    return u >= slip_ ? move : DOWN;
  }

  bool open(int cell) const { return !grid.is_wall(grid.row(cell), grid.col(cell)); }

  TracedGrid& grid;
  int start;
  int goal;

 private:
  double slip_;
  Prng& prng_;
  std::vector<int> distance_;

  int distance(int cell) const { return distance_[static_cast<std::size_t>(cell)]; }
};

// A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
// learner plays the default: the move that is the answer in the largest number of labelled cells.
class Learner {
 public:
  Learner(World& world, TracedGrid& view, Tracer& t)
      : world_(world),
        view_(view),
        t_(t),
        label(static_cast<std::size_t>(world.grid.size()), -1),
        shown_(static_cast<std::size_t>(world.grid.size()), -1) {}

  int move(int cell) const {
    const int labelled = label[static_cast<std::size_t>(cell)];
    return labelled != -1 ? labelled : default_;
  }

  bool labelled(int cell) const { return label[static_cast<std::size_t>(cell)] != -1; }

  // Add the expert's answer for one cell to the table.
  void ask_expert(int cell) {
    queries++;
    if (!labelled(cell)) {
      label[static_cast<std::size_t>(cell)] = world_.expert_move(cell);
      view_.mark_cell(cell, "done");
    }
  }

  // Retrain: work out the default move again and bring the picture up to date.
  void fit() {
    std::array<int, 4> counts = {0, 0, 0, 0};
    for (int answer : label) {
      if (answer != -1) {
        counts[static_cast<std::size_t>(answer)]++;
      }
    }
    default_ = 0;
    for (int candidate = 1; candidate < 4; candidate++) {
      if (counts[static_cast<std::size_t>(candidate)] > counts[static_cast<std::size_t>(default_)]) {
        default_ = candidate;
      }
    }
    const TracedGrid& grid = world_.grid;
    for (int cell = 0; cell < grid.size(); cell++) {
      if (!world_.open(cell) || cell == world_.goal) {
        continue;
      }
      if (move(cell) != shown_[static_cast<std::size_t>(cell)]) {
        shown_[static_cast<std::size_t>(cell)] = move(cell);
        view_.set_text(grid.row(cell), grid.col(cell), ARROWS[static_cast<std::size_t>(move(cell))]);
      }
    }
  }

  // Behaviour cloning's data: the expert walks from the start to the goal and every cell it
  // passes through is labelled with the move it made there.
  void demonstrate(int max_steps) {
    int cell = world_.start;
    int steps = 0;
    while (cell != world_.goal && steps < max_steps) {
      ask_expert(cell);
      cell = world_.after(cell, world_.expert_move(cell));
      steps++;
    }
  }

  // One episode of the learner acting on its own table, with slips. Fills `visited` with the cells
  // it stood in and returns whether it reached the goal.
  bool walk(int max_steps, bool shown, std::vector<int>& visited) {
    int cell = world_.start;
    visited.clear();
    if (shown) {
      view_.mark_cell(cell, "active");
    }
    while (cell != world_.goal && static_cast<int>(visited.size()) < max_steps) {
      visited.push_back(cell);
      const int made = world_.slipped(move(cell));
      const int arrived = world_.after(cell, made);
      if (shown && arrived != cell) {
        view_.mark_cell(cell, labelled(cell) ? "done" : "idle");
        view_.mark_cell(arrived, "active");
      }
      cell = arrived;
    }
    if (shown) {
      view_.mark_cell(cell, cell == world_.goal ? "target" : labelled(cell) ? "done" : "idle");
    }
    return cell == world_.goal;
  }

  // The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move.
  int success_rate(int trials, int max_steps, bool shown) {
    int reached = 0;
    std::vector<int> visited;
    for (int trial = 0; trial < trials; trial++) {
      const bool success = walk(max_steps, shown && trial == 0, visited);
      if (trial == 0 && shown) {
        t_.note(std::string("The learner's first test walk ") + (success ? "reaches the goal" : "never reaches the goal"));
      }
      reached += success ? 1 : 0;
    }
    return (100 * reached) / trials;
  }

 private:
  World& world_;
  TracedGrid& view_;
  Tracer& t_;

 public:
  std::vector<int> label;  // the expert's move for each cell it has labelled
  int queries = 0;  // how many times the expert has been asked

 private:
  int default_ = 0;
  std::vector<int> shown_;
};

// Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
// expert labels where it went) or by cloning alone (the expert simply demonstrates again).
// Returns the success rate after cloning and after every round.
std::vector<int> train(Learner& learner, const std::string& method, int demos, int rounds, int rollouts, int trials,
                       int max_steps, TracedPlot& chart, Tracer& t) {
  for (int demo = 0; demo < demos; demo++) {
    learner.demonstrate(max_steps);
  }
  learner.fit();
  std::vector<int> rates;
  std::vector<int> visited;
  for (int round = 0; round <= rounds; round++) {
    if (round > 0) {
      for (int rollout = 0; rollout < rollouts; rollout++) {
        if (method == "dagger") {
          learner.walk(max_steps, false, visited);
          for (int cell : visited) {
            learner.ask_expert(cell);
          }
        } else {
          learner.demonstrate(max_steps);
        }
      }
      learner.fit();
    }
    t.set("round", round);
    t.set("expert queries", learner.queries);
    int labelled = 0;
    for (int answer : learner.label) {
      labelled += answer != -1 ? 1 : 0;
    }
    t.set("labelled cells", labelled);
    const int rate = learner.success_rate(trials, max_steps, round == 0 || round == rounds);
    rates.push_back(rate);
    chart.add("success", round, rate);
    t.set("success %", rate);
  }
  return rates;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Labelled by the expert");
  t.legend("active", "Learner");
  t.legend("target", "Goal");
  TracedGrid grid = t.grid("expert", input["world"]);
  TracedGrid view = t.grid("learner", input["world"]);
  const int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  const int goal = grid.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  World world(grid, start, goal, input["slip"].as_double(), prng);
  grid.mark_cell(goal, "target");
  view.mark_cell(goal, "target");
  for (int cell = 0; cell < grid.size(); cell++) {
    if (cell != goal && world.open(cell)) {
      grid.set_text(grid.row(cell), grid.col(cell), ARROWS[static_cast<std::size_t>(world.expert_move(cell))]);
    }
  }
  TracedPlot chart = t.plot("success rate", {"success"}, "round", "walks that reach the goal, %");
  Learner learner(world, view, t);
  const std::string method = input["method"].as_string();
  const int rounds = static_cast<int>(input["rounds"].as_int());
  const std::vector<int> rates =
      train(learner, method, static_cast<int>(input["demos"].as_int()), rounds, static_cast<int>(input["rollouts"].as_int()),
            static_cast<int>(input["trials"].as_int()), static_cast<int>(input["max_steps"].as_int()), chart, t);
  if (rates.back() == 100) {
    t.note("After " + std::to_string(rounds) + " rounds every test walk reaches the goal");
  } else if (method == "dagger") {
    t.note("After " + std::to_string(rounds) + " rounds " + std::to_string(rates.back()) +
           "% of the test walks reach the goal");
  } else {
    t.note("More demonstrations of the same path add nothing: still " + std::to_string(rates.back()) + "% after " +
           std::to_string(rounds) + " rounds");
  }
}

ALGOVIZ_TOPIC("game-search/imitation-learning", run)

}  // namespace
