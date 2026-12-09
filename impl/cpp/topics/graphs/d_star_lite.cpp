// D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int INFINITY_COST = 1000000;  // the cost of a cell with no route to the goal; shown as an empty cell
const int SCALE = 100;  // a key [k1, k2] goes into the queue as the one number k1 * SCALE + k2 (every k2 here is below 100)

// a + b, where anything plus infinity is infinity.
int plus(int a, int b) { return a >= INFINITY_COST || b >= INFINITY_COST ? INFINITY_COST : a + b; }

// The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
//
// A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the goal towards the
// robot, so a cost is the length of the best route from the cell to the goal.
struct DStarLite {
  TracedGrid& grid;  // shows g; the search and the robot are drawn here
  TracedGrid& rhs_grid;  // shows rhs
  Tracer& t;
  int start;  // where the robot is
  int goal;
  std::vector<bool> blocked;  // walls that appeared after the map was drawn
  std::vector<int> g;
  std::vector<int> rhs;
  std::vector<bool> queued;
  std::vector<int> queued_key;
  TracedPriorityQueue open;
  int km = 0;  // how far the robot has moved since the first search: keeps old keys comparable
  int expanded = 0;
  std::string expanded_state = "visited";  // the colour of a cell expanded by this search
  std::vector<std::string> shown;  // each cell's search colour, under the robot's plan
  std::vector<bool> walked;

  DStarLite(TracedGrid& grid, TracedGrid& rhs_grid, Tracer& t, int start, int goal, std::vector<bool> blocked)
      : grid(grid),
        rhs_grid(rhs_grid),
        t(t),
        start(start),
        goal(goal),
        blocked(std::move(blocked)),
        g(grid.size(), INFINITY_COST),
        rhs(grid.size(), INFINITY_COST),
        queued(grid.size(), false),
        queued_key(grid.size(), 0),
        open(t.priority_queue("open", "g")),
        shown(grid.size(), "idle"),
        walked(grid.size(), false) {
    set_rhs(goal, 0);
    update_vertex(goal);
  }

  // -- costs ------------------------------------------------------------------------------------

  // The Manhattan distance: never more than the true number of steps.
  int h(int a, int b) const { return std::abs(grid.row(a) - grid.row(b)) + std::abs(grid.col(a) - grid.col(b)); }

  // The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall.
  int cost(int a, int b) const { return blocked[a] || blocked[b] ? INFINITY_COST : 1; }

  // The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number.
  int key(int s) const {
    int m = std::min(g[s], rhs[s]);
    return (m + h(start, s) + km) * SCALE + m;
  }

  // rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g.
  int best_rhs(int s) const {
    int n = next_step(s);
    return n == -1 ? INFINITY_COST : plus(cost(s, n), g[n]);
  }

  // -- what is shown ----------------------------------------------------------------------------

  void set_g(int s, int value) {
    g[s] = value;
    if (value == INFINITY_COST) {
      grid.clear(grid.row(s), grid.col(s));
    } else {
      grid.set_cell(s, value);
    }
  }

  void set_rhs(int s, int value) {
    rhs[s] = value;
    if (value == INFINITY_COST) {
      rhs_grid.clear(rhs_grid.row(s), rhs_grid.col(s));
    } else {
      rhs_grid.set_cell(s, value);
    }
  }

  // Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there.
  void paint(int s, const std::string& state) {
    shown[s] = state;
    if (s != start && s != goal && !walked[s] && !blocked[s]) {
      grid.mark_cell(s, state);
    }
  }

  // -- the algorithm ----------------------------------------------------------------------------

  // Put u in the queue if it is inconsistent, with its current key; forget it if it is not.
  void update_vertex(int u) {
    if (g[u] != rhs[u]) {
      int k = key(u);
      if (!queued[u] || queued_key[u] != k) {
        queued[u] = true;
        queued_key[u] = k;
        open.push(u, k);
        paint(u, "frontier");
      }
    } else if (queued[u]) {
      queued[u] = false;  // its entry stays in the queue, out of date, and is dropped when it comes up
    }
  }

  // Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller.
  void compute_shortest_path() {
    expanded = 0;
    while (!open.empty() && (open.min_priority() < key(start) || rhs[start] > g[start])) {
      double k_old = open.min_priority();
      int u = open.pop();
      if (!queued[u] || queued_key[u] != k_old) {
        continue;  // an out-of-date entry
      }
      int k_new = key(u);
      if (k_old < k_new) {
        queued_key[u] = k_new;  // the robot has moved since u was queued: queue it again, later
        open.push(u, k_new);
      } else if (g[u] > rhs[u]) {
        // Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
        queued[u] = false;
        set_g(u, rhs[u]);
        expanded++;
        paint(u, expanded_state);
        for (int s : grid.neighbors(u)) {
          int candidate = plus(cost(s, u), g[u]);
          if (s != goal && candidate < rhs[s]) {
            set_rhs(s, candidate);
          }
          update_vertex(s);
        }
      } else {
        // Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
        int g_old = g[u];
        set_g(u, INFINITY_COST);
        expanded++;
        paint(u, expanded_state);
        for (int s : grid.neighbors(u)) {
          if (s != goal && rhs[s] == plus(cost(s, u), g_old)) {
            set_rhs(s, best_rhs(s));
          }
          update_vertex(s);
        }
        update_vertex(u);
      }
    }
    t.set("expanded", expanded);
  }

  // A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches.
  void add_wall(int b) {
    int g_b = g[b];
    blocked[b] = true;
    grid.mark_cell(b, "rejected");
    rhs_grid.mark_cell(b, "rejected");
    for (int s : grid.neighbors(b)) {
      int before = blocked[s] ? INFINITY_COST : 1;  // what the step from s into b cost until now
      if (s != goal && rhs[s] == plus(before, g_b)) {
        set_rhs(s, best_rhs(s));  // s's best step was into b
      }
      update_vertex(s);
    }
    if (rhs[b] != INFINITY_COST) {
      set_rhs(b, INFINITY_COST);  // no step out of b is possible any more
    }
    update_vertex(b);
  }

  // The neighbour with the cheapest step plus cost to the goal, or -1 if every one is infinite. Untraced.
  int next_step(int s) const {
    const int r = grid.row(s), c = grid.col(s);
    int best = -1, best_cost = INFINITY_COST;
    const std::pair<int, int> around[] = {{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}};
    for (const auto& [nr, nc] : around) {
      if (nr >= 0 && nr < grid.rows() && nc >= 0 && nc < grid.cols() && !grid.is_wall(nr, nc)) {
        int n = grid.cell(nr, nc);
        int through = plus(cost(s, n), g[n]);
        if (through < best_cost) {
          best = n;
          best_cost = through;
        }
      }
    }
    return best;
  }

  // The cells from the robot to the goal, always taking the next step.
  std::vector<int> plan() const {
    std::vector<int> cells{start};
    while (cells.back() != goal) {
      cells.push_back(next_step(cells.back()));
    }
    return cells;
  }

  // Draw the robot's plan, or with an empty state put back the search colours under it.
  void show_plan(const std::vector<int>& cells, const std::string& state) {
    for (int s : cells) {
      if (s != start && s != goal && !walked[s]) {
        grid.mark_cell(s, state.empty() ? shown[s] : state);
      }
    }
  }
};

// How many cells a new search on the changed map would expand. Run without recording.
int from_scratch(TracedGrid& grid, TracedGrid& rhs_grid, Tracer& t, int start, int goal, const std::vector<bool>& blocked) {
  t.pause();
  DStarLite planner(grid, rhs_grid, t, start, goal, blocked);
  planner.compute_shortest_path();
  t.resume();
  return planner.expanded;
}

// Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.
//
// `changes` lists, for a number of moves, the cells that become walls once the robot has made that many.
std::vector<int> d_star_lite(TracedGrid& grid, TracedGrid& rhs_grid, Tracer& t, int start, int goal,
                             const std::vector<std::pair<int, std::vector<int>>>& changes) {
  DStarLite planner(grid, rhs_grid, t, start, goal, std::vector<bool>(grid.size(), false));
  grid.mark_cell(goal, "target");
  rhs_grid.mark_cell(goal, "target");
  grid.mark_cell(start, "pivot");
  planner.compute_shortest_path();
  std::vector<int> planned = planner.rhs[start] != INFINITY_COST ? planner.plan() : std::vector<int>{};
  planner.show_plan(planned, "path");
  std::vector<int> walked{start};
  int last = start;
  int moves = 0;
  while (planner.start != goal) {
    if (planner.rhs[planner.start] == INFINITY_COST) {
      t.note("rhs of the robot's cell is infinite: no route to the goal is left");
      break;
    }
    int step = planner.next_step(planner.start);
    planner.walked[planner.start] = true;
    grid.mark_cell(planner.start, "done");
    planner.start = step;
    grid.mark_cell(step, "pivot");
    walked.push_back(step);
    moves++;
    t.set("moves", moves);
    std::vector<int> new_walls;
    for (const auto& [after, cells] : changes) {
      if (after == moves) {
        new_walls.insert(new_walls.end(), cells.begin(), cells.end());
      }
    }
    if (new_walls.empty() || step == goal) {
      continue;
    }
    t.note("The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again");
    planner.show_plan(planned, "");
    planner.km += planner.h(last, planner.start);
    last = planner.start;
    t.set("km", planner.km);
    for (int b : new_walls) {
      if (b != planner.start && b != goal && !planner.blocked[b] && !grid.is_wall(grid.row(b), grid.col(b))) {
        planner.add_wall(b);
      }
    }
    planner.expanded_state = "tree";
    planner.compute_shortest_path();
    int fresh = from_scratch(grid, rhs_grid, t, planner.start, goal, planner.blocked);
    t.note("Cells expanded to repair the plan: " + std::to_string(planner.expanded) +
           ". A new search from scratch would expand " + std::to_string(fresh));
    planned = planner.rhs[planner.start] != INFINITY_COST ? planner.plan() : std::vector<int>{};
    planner.show_plan(planned, "path");
  }
  return walked;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Robot");
  t.legend("done", "Walked");
  t.legend("rejected", "New wall");
  t.legend("visited", "Expanded");
  t.legend("tree", "Repaired");
  TracedGrid grid = t.grid("g", input["grid"]);
  TracedGrid rhs_grid = t.grid("rhs", input["grid"]);
  std::vector<std::pair<int, std::vector<int>>> changes;
  for (const Json& change : input["changes"].as_array()) {
    std::vector<int> cells;
    for (const Json& wall : change["walls"].as_array()) {
      cells.push_back(grid.cell(static_cast<int>(wall[0].as_int()), static_cast<int>(wall[1].as_int())));
    }
    changes.emplace_back(static_cast<int>(change["after"].as_int()), cells);
  }
  int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  int goal = grid.cell(static_cast<int>(input["goal"][0].as_int()), static_cast<int>(input["goal"][1].as_int()));
  d_star_lite(grid, rhs_grid, t, start, goal, changes);
}

ALGOVIZ_TOPIC("graphs/d-star-lite", run)

}  // namespace
