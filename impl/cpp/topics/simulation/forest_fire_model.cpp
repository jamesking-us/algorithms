// The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//
// Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
// before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
// of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
// chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
// large fires and grows again.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int EMPTY = 0;
constexpr int TREE = 1;
constexpr int BURNING = 2;
constexpr int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // above, right, below, left

using Cells = std::vector<std::vector<int>>;

// Whether a neighbour of (r, c) above, right, below or left of it is burning.
bool burning_neighbour(const Cells& cells, int r, int c) {
  const int rows = static_cast<int>(cells.size());
  const int cols = static_cast<int>(cells[0].size());
  for (const auto& step : STEPS) {
    const int nr = r + step[0];
    const int nc = c + step[1];
    if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr][nc] == BURNING) return true;
  }
  return false;
}

// One generation. `cells` is the old forest and is only read; returns the new one. The random draws are made in
// reading order: one for every tree with no burning neighbour, one for every empty cell.
Cells next_generation(TracedGrid& forest, const Cells& cells, double grow, double lightning, Prng& prng) {
  const int rows = static_cast<int>(cells.size());
  const int cols = static_cast<int>(cells[0].size());
  Cells after = cells;
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (cells[r][c] == BURNING) {
        after[r][c] = EMPTY;
        forest.mark(r, c, "idle");
      } else if (cells[r][c] == TREE) {
        if (burning_neighbour(cells, r, c)) {
          after[r][c] = BURNING;
          forest.mark(r, c, "path");
        } else if (prng.next_double() < lightning) {
          after[r][c] = BURNING;
          forest.mark(r, c, "frontier");
        }
      } else if (prng.next_double() < grow) {
        after[r][c] = TREE;
        forest.mark(r, c, "done");
      }
    }
  }
  return after;
}

int count(const Cells& cells, int state) {
  int total = 0;
  for (const auto& row : cells) {
    for (int cell : row) total += cell == state ? 1 : 0;
  }
  return total;
}

// Run for `generations` generations, or until nothing burns and nothing can grow or ignite.
Cells forest_fire(TracedGrid& forest, TracedPlot& chart, Tracer& t, Cells cells, double grow, double lightning,
                  int generations, Prng& prng) {
  chart.add("trees", 0, count(cells, TREE));
  chart.add("burning", 0, count(cells, BURNING));
  for (int generation = 1; generation <= generations; generation++) {
    cells = next_generation(forest, cells, grow, lightning, prng);
    t.set("generation", generation);
    chart.add("trees", generation, count(cells, TREE));
    chart.add("burning", generation, count(cells, BURNING));
    if (count(cells, BURNING) == 0 && grow == 0 && lightning == 0) {
      t.note("Nothing is burning and nothing can grow: the fire is out.");
      break;
    }
  }
  return cells;
}

// Trees on `density` percent of the cells, chosen at random, with fires at the cells listed in `fires`.
Cells starting_forest(const Json& input, Prng& prng) {
  const int rows = static_cast<int>(input["rows"].as_int());
  const int cols = static_cast<int>(input["cols"].as_int());
  const int density = static_cast<int>(input["density"].as_int());
  Cells cells(static_cast<std::size_t>(rows), std::vector<int>(static_cast<std::size_t>(cols), EMPTY));
  for (auto& row : cells) {
    for (int& cell : row) cell = prng.next_int(100) < density ? TREE : EMPTY;
  }
  if (input.contains("fires")) {
    for (const Json& fire : input["fires"].as_array()) {
      cells[static_cast<std::size_t>(fire[0].as_int())][static_cast<std::size_t>(fire[1].as_int())] = BURNING;
    }
  }
  return cells;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Tree");
  t.legend("path", "Burning");
  t.legend("frontier", "Struck by lightning");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Cells cells = starting_forest(input, prng);
  const int rows = static_cast<int>(input["rows"].as_int());
  const int cols = static_cast<int>(input["cols"].as_int());
  Json::Array lines;
  for (int r = 0; r < rows; r++) lines.emplace_back(std::string(static_cast<std::size_t>(cols), '.'));
  TracedGrid forest = t.grid("forest", Json(Json::Object{{"cells", Json(std::move(lines))}}));
  for (int r = 0; r < forest.rows(); r++) {
    for (int c = 0; c < forest.cols(); c++) {
      if (cells[r][c] == TREE) {
        forest.mark(r, c, "done");
      } else if (cells[r][c] == BURNING) {
        forest.mark(r, c, "path");
      }
    }
  }
  TracedPlot chart = t.plot("forest", {"trees", "burning"}, "generation", "cells");
  const double grow = input["grow"].as_double();
  const double lightning = input["lightning"].as_double();
  t.set("p (grow)", grow);
  t.set("f (lightning)", lightning);
  forest_fire(forest, chart, t, cells, grow, lightning, static_cast<int>(input["generations"].as_int()), prng);
}

ALGOVIZ_TOPIC("simulation/forest-fire-model", run)

}  // namespace
