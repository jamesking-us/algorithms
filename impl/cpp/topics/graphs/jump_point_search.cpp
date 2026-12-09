// Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kStraight = 10, kDiagonal = 14;  // the cost of one step: 14 is close to 10·√2

// The four straight steps, then the diagonals.
const std::array<std::pair<int, int>, 8> kCompass = {
    {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}}};

int sign(int x) { return (x > 0) - (x < 0); }

std::string compass_name(int dr, int dc) {
  const std::array<std::string, 3> rows = {"north", "", "south"};
  const std::array<std::string, 3> cols = {"west", "", "east"};
  const std::string& vertical = rows[dr + 1];
  const std::string& horizontal = cols[dc + 1];
  return vertical + (!vertical.empty() && !horizontal.empty() ? "-" : "") + horizontal;
}

// The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after.
int octile(const TracedGrid& grid, int a, int b) {
  int rows = std::abs(grid.row(a) - grid.row(b));
  int cols = std::abs(grid.col(a) - grid.col(b));
  return kStraight * std::max(rows, cols) + (kDiagonal - kStraight) * std::min(rows, cols);
}

bool is_open(const TracedGrid& grid, int r, int c) {
  return 0 <= r && r < grid.rows() && 0 <= c && c < grid.cols() && !grid.is_wall(r, c);
}

// Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
// both cells it passes between must be open.
bool can_step(const TracedGrid& grid, int r, int c, int dr, int dc) {
  return is_open(grid, r + dr, c + dc) && is_open(grid, r + dr, c) && is_open(grid, r, c + dc);
}

// After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be
// reached through here? It must if it is open and the cell behind it is a wall: then nothing could step
// to it diagonally from the cell we came from.
bool forced(const TracedGrid& grid, int r, int c, int dr, int dc, int side) {
  int beside_r = r + side * dc, beside_c = c + side * dr;
  return is_open(grid, beside_r, beside_c) && !is_open(grid, beside_r - dr, beside_c - dc);
}

// One search on one grid, with the cells it has shown so far.
class JumpPointSearch {
 public:
  JumpPointSearch(TracedGrid& grid, Tracer& t, int goal)
      : grid_(grid), t_(t), goal_(goal), shown_(grid.size(), false) {
    shown_[goal] = true;
  }

  int scanned() const { return scanned_; }
  int expanded() const { return expanded_; }

  // Return the cells of a cheapest path from start to the goal, or an empty list if there is none.
  std::vector<int> search(int start) {
    std::vector<int> cost(grid_.size(), -1);
    std::vector<int> parent(grid_.size(), -1);
    std::vector<bool> done(grid_.size(), false);
    TracedPriorityQueue open_set = t_.priority_queue("open", "grid");

    grid_.mark_cell(goal_, "target");
    cost[start] = 0;
    shown_[start] = true;
    grid_.set_cell(start, 0);
    grid_.mark_cell(start, "frontier");
    open_set.push(start, octile(grid_, start, goal_));

    while (!open_set.empty()) {
      int u = open_set.pop();
      if (done[u]) {
        continue;  // a stale entry: u was expanded earlier at a lower cost
      }
      done[u] = true;
      expanded_ += 1;
      t_.set("expanded", expanded_);
      grid_.mark_cell(u, "active");
      if (u == goal_) {
        break;
      }
      for (auto [dr, dc] : directions(u, parent[u])) {
        t_.set("scan", compass_name(dr, dc));
        int v = jump(grid_.row(u), grid_.col(u), dr, dc);
        if (v == -1 || done[v]) {
          continue;
        }
        explain(v, dr, dc);
        int candidate = cost[u] + octile(grid_, u, v);
        if (cost[v] == -1 || candidate < cost[v]) {
          cost[v] = candidate;
          parent[v] = u;
          shown_[v] = true;
          grid_.set_cell(v, candidate);
          grid_.mark_cell(v, "frontier");
          open_set.push(v, candidate + octile(grid_, v, goal_));
        }
      }
      grid_.mark_cell(u, "done");
    }

    if (!done[goal_]) {
      t_.note("The open set is empty: there is no route to the goal");
      return {};
    }
    t_.set("path cost", cost[goal_]);
    return mark_path(parent);
  }

 private:
  // Scan from (r, c) in direction (dr, dc) and return the first jump point, or -1 if the scan ends at a wall.
  // A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from which a straight
  // scan finds one of those.
  int jump(int r, int c, int dr, int dc) {
    while (can_step(grid_, r, c, dr, dc)) {
      r += dr;
      c += dc;
      int cell = grid_.cell(r, c);
      if (cell == goal_) {
        return cell;
      }
      if (dr == 0 || dc == 0) {
        if (forced(grid_, r, c, dr, dc, 1) || forced(grid_, r, c, dr, dc, -1)) {
          return cell;
        }
      } else if (jump(r, c, dr, 0) != -1) {
        return cell;
      } else if (jump(r, c, 0, dc) != -1) {
        return cell;
      }
      pass_over(cell);
    }
    return -1;
  }

  // Show that a scan went through a cell without stopping: it never enters the queue from this direction.
  void pass_over(int cell) {
    if (!shown_[cell]) {
      shown_[cell] = true;
      scanned_ += 1;
      grid_.mark_cell(cell, "visited");
    }
  }

  // The directions worth scanning from a cell, given the jump point it was reached from. Every other
  // direction leads to cells that are reached at least as cheaply without passing through this cell.
  std::vector<std::pair<int, int>> directions(int cell, int parent) const {
    if (parent == -1) {
      return {kCompass.begin(), kCompass.end()};
    }
    int r = grid_.row(cell), c = grid_.col(cell);
    int dr = sign(r - grid_.row(parent));
    int dc = sign(c - grid_.col(parent));
    if (dr != 0 && dc != 0) {
      return {{dr, 0}, {0, dc}, {dr, dc}};
    }
    std::vector<std::pair<int, int>> result = {{dr, dc}};
    for (int side : {1, -1}) {
      if (forced(grid_, r, c, dr, dc, side)) {
        result.push_back({side * dc, side * dr});
        result.push_back({dr + side * dc, dc + side * dr});
      }
    }
    return result;
  }

  // Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does.
  void explain(int v, int dr, int dc) {
    int kind = dr == 0 || dc == 0 ? 0 : 1;
    if (v == goal_ || explained_[kind]) {
      return;
    }
    explained_[kind] = true;
    std::string where = "(" + std::to_string(grid_.row(v)) + ", " + std::to_string(grid_.col(v)) + ")";
    if (kind == 0) {
      t_.note("The scan stops at " + where + ": a wall hides the cell beside it from the cells behind, " +
              "so a best path to that cell may have to turn here");
    } else {
      t_.note("The diagonal scan stops at " + where + ": a straight scan from it reaches the goal or a cell " +
              "where a path may turn, so a best path may leave the diagonal here");
    }
  }

  // Walk back from the goal through the jump points, filling in the cells between them.
  std::vector<int> mark_path(const std::vector<int>& parent) {
    std::vector<int> path = {goal_};
    int cell = goal_;
    while (parent[cell] != -1) {
      int previous = parent[cell];
      int r = grid_.row(cell), c = grid_.col(cell);
      int dr = sign(grid_.row(previous) - r);
      int dc = sign(grid_.col(previous) - c);
      while (cell != previous) {
        r += dr;
        c += dc;
        cell = grid_.cell(r, c);
        path.push_back(cell);
      }
    }
    std::reverse(path.begin(), path.end());
    for (int step : path) {
      grid_.mark_cell(step, "path");
    }
    return path;
  }

  TracedGrid& grid_;
  Tracer& t_;
  int goal_;
  std::vector<bool> shown_;  // cells that already have a colour: scanned, queued or the goal
  int scanned_ = 0;          // how many cells the scans have passed over
  int expanded_ = 0;         // how many cells have been taken off the queue and expanded
  std::array<bool, 2> explained_ = {false, false};  // whether a straight and a diagonal jump point have been explained yet
};

// How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.
// It uses one of the tracer's queues so that ties are broken the same way in every language.
int a_star_expansions(const TracedGrid& grid, Tracer& t, int start, int goal) {
  std::vector<int> cost(grid.size(), -1);
  std::vector<bool> done(grid.size(), false);
  TracedPriorityQueue queue = t.priority_queue("a-star");
  cost[start] = 0;
  queue.push(start, octile(grid, start, goal));
  int expanded = 0;
  while (!queue.empty()) {
    int u = queue.pop();
    if (done[u]) {
      continue;
    }
    done[u] = true;
    expanded += 1;
    if (u == goal) {
      break;
    }
    int r = grid.row(u), c = grid.col(u);
    for (auto [dr, dc] : kCompass) {
      if (can_step(grid, r, c, dr, dc)) {
        int v = grid.cell(r + dr, c + dc);
        int candidate = cost[u] + (dr == 0 || dc == 0 ? kStraight : kDiagonal);
        if (cost[v] == -1 || candidate < cost[v]) {
          cost[v] = candidate;
          queue.push(v, candidate + octile(grid, v, goal));
        }
      }
    }
  }
  return expanded;
}

// Return the cells of a cheapest path from start to goal, or an empty list if there is none.
// Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
std::vector<int> jump_point_search(TracedGrid& grid, Tracer& t, int start, int goal) {
  JumpPointSearch search(grid, t, goal);
  std::vector<int> path = search.search(start);
  t.pause();  // the comparison is not part of the search: run it without recording
  int plain = a_star_expansions(grid, t, start, goal);
  t.resume();
  t.note("Jump point search took " + std::to_string(search.expanded()) + " cells off its queue and scanned " +
         std::to_string(search.scanned()) + ". A* on the same map takes " + std::to_string(plain) +
         " cells off its queue");
  return path;
}

void run(const Json& input, Tracer& t) {
  TracedGrid grid = t.grid("grid", input["grid"]);
  int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  int goal = grid.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  jump_point_search(grid, t, start, goal);
}

ALGOVIZ_TOPIC("graphs/jump-point-search", run)

}  // namespace
