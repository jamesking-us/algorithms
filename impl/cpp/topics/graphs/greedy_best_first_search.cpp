// Greedy best-first search on a grid: always expand the cell that looks closest to the goal.
#include <algorithm>
#include <cstdlib>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The number of steps from a to b if there were no walls.
int manhattan(const TracedGrid& grid, int a, int b) {
  return std::abs(grid.row(a) - grid.row(b)) + std::abs(grid.col(a) - grid.col(b));
}

// Return the cells of a path from start to goal, not always a shortest one, or an empty list if there is none.
std::vector<int> greedy_best_first_search(TracedGrid& grid, Tracer& t, int start, int goal) {
  std::vector<int> parent(grid.size(), -1);
  std::vector<bool> discovered(grid.size(), false);
  TracedPriorityQueue open_set = t.priority_queue("open", "grid");

  grid.mark_cell(goal, "target");
  discovered[start] = true;
  grid.set_cell(start, manhattan(grid, start, goal));
  grid.mark_cell(start, "frontier");
  open_set.push(start, manhattan(grid, start, goal));

  bool reached = false;
  while (!open_set.empty()) {
    int u = open_set.pop();
    grid.mark_cell(u, "active");
    if (u == goal) {
      reached = true;
      break;
    }
    for (int v : grid.neighbors(u)) {
      if (!discovered[v]) {
        discovered[v] = true;
        parent[v] = u;  // the first way in is kept, however long it was
        int estimate = manhattan(grid, v, goal);
        grid.set_cell(v, estimate);
        grid.mark_cell(v, "frontier");
        open_set.push(v, estimate);
      }
    }
    grid.mark_cell(u, "visited");
  }

  std::vector<int> path;
  if (reached) {
    int cell = goal;
    while (cell != -1) {
      path.push_back(cell);
      grid.mark_cell(cell, "path");
      cell = parent[cell];
    }
    std::reverse(path.begin(), path.end());
    t.set("steps", path.size() - 1);
  } else {
    t.note("The open set is empty: there is no route to the goal");
  }
  return path;
}

void run(const Json& input, Tracer& t) {
  TracedGrid grid = t.grid("grid", input["grid"]);
  int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  int goal = grid.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  greedy_best_first_search(grid, t, start, goal);
}

ALGOVIZ_TOPIC("graphs/greedy-best-first-search", run)

}  // namespace
