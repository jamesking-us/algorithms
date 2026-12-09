// A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.
#include <algorithm>
#include <cstdlib>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The number of steps from a to b if there were no walls: never an overestimate.
int manhattan(const TracedGrid& grid, int a, int b) {
  return std::abs(grid.row(a) - grid.row(b)) + std::abs(grid.col(a) - grid.col(b));
}

// Return the cells of a shortest path from start to goal, or an empty list if there is none.
std::vector<int> a_star(TracedGrid& grid, Tracer& t, int start, int goal) {
  const int unreached = grid.size();
  std::vector<int> cost(grid.size(), unreached);
  std::vector<int> parent(grid.size(), -1);
  std::vector<bool> done(grid.size(), false);
  TracedPriorityQueue open_set = t.priority_queue("open", "grid");

  grid.mark_cell(goal, "target");
  cost[start] = 0;
  grid.set_cell(start, 0);
  grid.mark_cell(start, "frontier");
  open_set.push(start, manhattan(grid, start, goal));

  while (!open_set.empty()) {
    int u = open_set.pop();
    if (done[u]) {
      continue;  // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    grid.mark_cell(u, "active");
    if (u == goal) {
      break;
    }
    for (int v : grid.neighbors(u)) {
      int candidate = cost[u] + 1;
      if (candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = u;
        grid.set_cell(v, candidate);
        grid.mark_cell(v, "frontier");
        open_set.push(v, candidate + manhattan(grid, v, goal));
      }
    }
    grid.mark_cell(u, "visited");
  }

  std::vector<int> path;
  if (done[goal]) {
    int cell = goal;
    while (cell != -1) {
      path.push_back(cell);
      grid.mark_cell(cell, "path");
      cell = parent[cell];
    }
    std::reverse(path.begin(), path.end());
  } else {
    t.note("The open set is empty: there is no route to the goal");
  }
  return path;
}

void run(const Json& input, Tracer& t) {
  TracedGrid grid = t.grid("grid", input["grid"]);
  int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  int goal = grid.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  a_star(grid, t, start, goal);
}

ALGOVIZ_TOPIC("graphs/a-star", run)

}  // namespace
