// Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The four straight steps, then the diagonals.
const int STEPS[8][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}};

// The square root by Newton's iteration.
//
// Lengths along a line at any angle need real square roots. Newton's iteration is written out, with a fixed number
// of steps, so that all four languages of this site compute exactly the same numbers. In your own code, call the
// library's sqrt.
double square_root(double value) {
  if (value <= 0.0) {
    return 0.0;
  }
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 40; ++i) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// The straight-line distance between the centres of two cells.
double distance(const TracedGrid& grid, int a, int b) {
  int dr = grid.row(a) - grid.row(b);
  int dc = grid.col(a) - grid.col(b);
  return square_root(dr * dr + dc * dc);
}

bool is_open(const TracedGrid& grid, int r, int c) {
  return r >= 0 && r < grid.rows() && c >= 0 && c < grid.cols() && !grid.is_wall(r, c);
}

// A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open.
bool can_step(const TracedGrid& grid, int r, int c, int dr, int dc) {
  return is_open(grid, r + dr, c + dc) && is_open(grid, r + dr, c) && is_open(grid, r, c + dc);
}

// The cells that the straight segment from the centre of a to the centre of b passes through, after a.
//
// Only whole numbers are used. `error` says which grid line the segment crosses next: a line between columns if it
// is positive, a line between rows if it is negative, and a corner of four cells if it is zero. At a corner the
// segment also touches the two cells beside it; with `corners` they are included.
std::vector<int> line_cells(const TracedGrid& grid, int a, int b, bool corners) {
  int r = grid.row(a), c = grid.col(a);
  const int r_end = grid.row(b), c_end = grid.col(b);
  const int rows = std::abs(r_end - r), cols = std::abs(c_end - c);
  const int step_r = r_end > r ? 1 : -1;
  const int step_c = c_end > c ? 1 : -1;
  int error = cols - rows;
  std::vector<int> cells;
  while (r != r_end || c != c_end) {
    if (error > 0) {
      c += step_c;
      error -= 2 * rows;
    } else if (error < 0) {
      r += step_r;
      error += 2 * cols;
    } else {
      if (corners) {
        cells.push_back(grid.cell(r, c + step_c));
        cells.push_back(grid.cell(r + step_r, c));
      }
      r += step_r;
      c += step_c;
      error += 2 * cols - 2 * rows;
    }
    cells.push_back(grid.cell(r, c));
  }
  return cells;
}

// Whether the segment between the centres of a and b touches no wall.
bool line_of_sight(const TracedGrid& grid, int a, int b) {
  for (int cell : line_cells(grid, a, b, true)) {
    if (grid.is_wall(grid.row(cell), grid.col(cell))) {
      return false;
    }
  }
  return true;
}

// Return the turning points of a short any-angle path from start to goal, or an empty list if there is none.
std::vector<int> theta_star(TracedGrid& grid, Tracer& t, int start, int goal) {
  std::vector<double> cost(grid.size(), 0.0);
  std::vector<int> parent(grid.size(), -1);
  std::vector<bool> done(grid.size(), false);
  TracedPriorityQueue open_set = t.priority_queue("open", "grid");
  bool explained = false;
  int expanded = 0;

  grid.mark_cell(goal, "target");
  parent[start] = start;
  grid.set_real(grid.row(start), grid.col(start), 0.0);
  grid.mark_cell(start, "frontier");
  open_set.push(start, distance(grid, start, goal));

  while (!open_set.empty()) {
    int u = open_set.pop();
    if (done[u]) {
      continue;  // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    expanded++;
    t.set("expanded", expanded);
    grid.mark_cell(u, "active");
    if (u == goal) {
      break;
    }
    const int r = grid.row(u), c = grid.col(u);
    for (const auto& step : STEPS) {
      const int dr = step[0], dc = step[1];
      if (!can_step(grid, r, c, dr, dc)) {
        continue;
      }
      int v = grid.cell(r + dr, c + dc);
      if (done[v]) {
        continue;
      }
      int p = parent[u];
      int via;
      double candidate;
      if (line_of_sight(grid, p, v)) {
        via = p;  // straight from u's parent, skipping u
        candidate = cost[p] + distance(grid, p, v);
      } else {
        via = u;  // one step from u, as in A*
        candidate = cost[u] + distance(grid, u, v);
      }
      if (parent[v] == -1 || candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = via;
        grid.set_real(r + dr, c + dc, candidate);
        grid.mark_cell(v, "frontier");
        open_set.push(v, candidate + distance(grid, v, goal));
        if (via != u && !explained) {
          explained = true;
          t.note("(" + std::to_string(r + dr) + ", " + std::to_string(c + dc) + ") can see (" +
                 std::to_string(grid.row(via)) + ", " + std::to_string(grid.col(via)) + "), the parent of (" +
                 std::to_string(r) + ", " + std::to_string(c) + "): its cost is measured along the straight line from there");
        }
      }
    }
    grid.mark_cell(u, "visited");
  }

  if (!done[goal]) {
    t.note("The open set is empty: there is no route to the goal");
    return {};
  }
  std::vector<int> points{goal};
  while (points.back() != start) {
    points.push_back(parent[points.back()]);
  }
  std::reverse(points.begin(), points.end());
  for (std::size_t k = 1; k < points.size(); ++k) {
    for (int cell : line_cells(grid, points[k - 1], points[k], false)) {
      grid.mark_cell(cell, "path");
    }
  }
  for (int point : points) {
    grid.mark_cell(point, "pivot");
  }
  t.set("Theta* length", cost[goal]);
  return points;
}

// What plain A* found: its path, its length and how many cells it expanded.
struct AStarResult {
  std::vector<int> path;
  double length;
  int expanded;
};

// Plain A* with the same eight steps and the same estimate.
AStarResult a_star(const TracedGrid& grid, Tracer& t, int start, int goal) {
  std::vector<double> cost(grid.size(), 0.0);
  std::vector<int> parent(grid.size(), -1);
  std::vector<bool> done(grid.size(), false);
  TracedPriorityQueue queue = t.priority_queue("a-star queue");
  parent[start] = start;
  queue.push(start, distance(grid, start, goal));
  int expanded = 0;
  while (!queue.empty()) {
    int u = queue.pop();
    if (done[u]) {
      continue;
    }
    done[u] = true;
    expanded++;
    if (u == goal) {
      break;
    }
    const int r = grid.row(u), c = grid.col(u);
    for (const auto& step : STEPS) {
      if (can_step(grid, r, c, step[0], step[1])) {
        int v = grid.cell(r + step[0], c + step[1]);
        double candidate = cost[u] + distance(grid, u, v);
        if (parent[v] == -1 || candidate < cost[v]) {
          cost[v] = candidate;
          parent[v] = u;
          queue.push(v, candidate + distance(grid, v, goal));
        }
      }
    }
  }
  if (!done[goal]) {
    return {{}, 0.0, expanded};
  }
  std::vector<int> path{goal};
  while (path.back() != start) {
    path.push_back(parent[path.back()]);
  }
  std::reverse(path.begin(), path.end());
  return {path, cost[goal], expanded};
}

// Run A* without recording it, and draw its path on a second copy of the map.
void compare(const TracedGrid& grid, TracedGrid& a_star_grid, Tracer& t, int start, int goal) {
  t.pause();
  AStarResult found = a_star(grid, t, start, goal);
  t.resume();
  a_star_grid.mark_cell(goal, "target");
  for (int cell : found.path) {
    a_star_grid.mark_cell(cell, "path");
  }
  t.set("A* length", found.length);
  t.note("A* with the same eight steps can only turn at 45 or 90 degrees. It expanded " +
         std::to_string(found.expanded) + " cells");
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Turning point");
  TracedGrid grid = t.grid("map", input["grid"]);
  int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  int goal = grid.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  if (!theta_star(grid, t, start, goal).empty()) {
    TracedGrid a_star_grid = t.grid("a-star", input["grid"]);
    compare(grid, a_star_grid, t, start, goal);
  }
}

ALGOVIZ_TOPIC("graphs/theta-star", run)

}  // namespace
