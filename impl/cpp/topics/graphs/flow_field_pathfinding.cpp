// Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//
// When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
// the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
// one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
// arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
// still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
// that stays inside the cells it passes through.
#include <algorithm>
#include <cstdlib>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Cell = std::pair<int, int>;
using Point = std::pair<double, double>;
using Table = std::vector<std::vector<int>>;

constexpr int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // up, right, down, left: the order ties are broken in
const char* const ARROWS[4] = {"↑", "→", "↓", "←"};
constexpr int SHARP = 3;  // field samples along each side of a cell, so that cells show as blocks

int& at(Table& a, int r, int c) { return a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; }
int at(const Table& a, int r, int c) { return a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; }
char cell(const std::vector<std::string>& cells, int r, int c) {
  return cells[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
}

// Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none).
Table distances(const std::vector<std::string>& cells, Cell goal, TracedGrid& cost) {
  const int rows = static_cast<int>(cells.size()), cols = static_cast<int>(cells[0].size());
  Table dist(static_cast<std::size_t>(rows), std::vector<int>(static_cast<std::size_t>(cols), -1));
  at(dist, goal.first, goal.second) = 0;
  cost.set(goal.first, goal.second, 0);
  std::deque<Cell> queue = {goal};
  while (!queue.empty()) {
    const auto [r, c] = queue.front();
    queue.pop_front();
    for (const auto& step : STEPS) {
      const int nr = r + step[0], nc = c + step[1];
      if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cell(cells, nr, nc) != '#' && at(dist, nr, nc) < 0) {
        at(dist, nr, nc) = at(dist, r, c) + 1;
        cost.set(nr, nc, at(dist, nr, nc));
        queue.emplace_back(nr, nc);
      }
    }
  }
  return dist;
}

// Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none).
Table flow(const Table& dist, TracedGrid& cost) {
  const int rows = static_cast<int>(dist.size()), cols = static_cast<int>(dist[0].size());
  Table arrow(static_cast<std::size_t>(rows), std::vector<int>(static_cast<std::size_t>(cols), -1));
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (at(dist, r, c) <= 0) continue;  // a wall, an unreachable cell or the goal itself
      for (int k = 0; k < 4; k++) {       // the first neighbour one step nearer the goal
        const int nr = r + STEPS[k][0], nc = c + STEPS[k][1];
        if (0 <= nr && nr < rows && 0 <= nc && nc < cols && at(dist, nr, nc) == at(dist, r, c) - 1) {
          at(arrow, r, c) = k;
          break;
        }
      }
      cost.set_text(r, c, ARROWS[at(arrow, r, c)]);
    }
  }
  return arrow;
}

// Whether open cell a goes before open cell b in A*.
bool better(Cell a, Cell b, const Table& g, Cell goal) {
  const int ha = std::abs(a.first - goal.first) + std::abs(a.second - goal.second);
  const int hb = std::abs(b.first - goal.first) + std::abs(b.second - goal.second);
  const int fa = at(g, a.first, a.second) + ha, fb = at(g, b.first, b.second) + hb;
  if (fa != fb) return fa < fb;
  if (ha != hb) return ha < hb;
  return a < b;
}

// A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
// The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell.
int a_star(const std::vector<std::string>& cells, Cell start, Cell goal) {
  const int rows = static_cast<int>(cells.size()), cols = static_cast<int>(cells[0].size());
  Table g(static_cast<std::size_t>(rows), std::vector<int>(static_cast<std::size_t>(cols), -1));
  Table closed(static_cast<std::size_t>(rows), std::vector<int>(static_cast<std::size_t>(cols), 0));
  at(g, start.first, start.second) = 0;
  std::vector<Cell> frontier = {start};
  int expanded = 0;
  while (!frontier.empty()) {
    std::size_t pick = 0;
    for (std::size_t i = 1; i < frontier.size(); i++)
      if (better(frontier[i], frontier[pick], g, goal)) pick = i;
    const auto [r, c] = frontier[pick];
    frontier.erase(frontier.begin() + static_cast<std::ptrdiff_t>(pick));
    if (at(closed, r, c)) continue;
    at(closed, r, c) = 1;
    expanded++;
    if (Cell{r, c} == goal) break;
    for (const auto& step : STEPS) {
      const int nr = r + step[0], nc = c + step[1];
      if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cell(cells, nr, nc) != '#' && !at(closed, nr, nc)) {
        if (at(g, nr, nc) < 0 || at(g, r, c) + 1 < at(g, nr, nc)) {
          at(g, nr, nc) = at(g, r, c) + 1;
          frontier.emplace_back(nr, nc);
        }
      }
    }
  }
  return expanded;
}

// Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b.
double area2(const Point& a, const Point& b, const Point& c) {
  return (b.first - a.first) * (c.second - a.second) - (b.second - a.second) * (c.first - a.first);
}

using Gate = std::pair<Point, Point>;

// The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
// A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point.
std::vector<Gate> portals(const std::vector<Cell>& route, int rows) {
  const Point first{static_cast<double>(route[0].second), static_cast<double>(rows - 1 - route[0].first)};
  std::vector<Gate> edges = {{first, first}};
  for (std::size_t k = 0; k + 1 < route.size(); k++) {
    const auto [r, c] = route[k];
    const auto [nr, nc] = route[k + 1];
    const double x = c, y = rows - 1 - r;
    const int dx = nc - c, dy = r - nr;  // the step, with y pointing up
    const double mx = x + dx * 0.5, my = y + dy * 0.5;  // the middle of the shared edge
    // The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
    edges.push_back({{mx - dy * 0.5, my + dx * 0.5}, {mx + dy * 0.5, my - dx * 0.5}});
  }
  const Point last{static_cast<double>(route.back().second), static_cast<double>(rows - 1 - route.back().first)};
  edges.push_back({last, last});
  return edges;
}

// Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last.
void turn(std::vector<Point>& corners, const Point& p, TracedPlane& crowd) {
  if (p == corners.back()) return;
  if (corners.size() >= 2 && area2(corners[corners.size() - 2], corners.back(), p) == 0.0) {
    corners.back() = p;
    crowd.path("taut path", corners, false, "path");
  } else {
    corners.push_back(p);
    crowd.extend("taut path", p.first, p.second);
  }
}

// The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
// passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path.
std::vector<Point> funnel(const std::vector<Gate>& gates, TracedPlane& crowd) {
  Point apex = gates[0].first, left = apex, right = apex;
  std::size_t apex_at = 0, left_at = 0, right_at = 0;
  std::vector<Point> corners = {apex};
  crowd.path("taut path", corners, false, "path");
  std::size_t i = 1;
  while (i < gates.size()) {
    const auto& [new_left, new_right] = gates[i];
    if (area2(apex, right, new_right) >= 0.0) {  // the right side can swing in (or stay)
      if (apex == right || area2(apex, left, new_right) < 0.0) {
        right = new_right;
        right_at = i;
      } else {  // it would cross the left side: the left end is a corner
        turn(corners, left, crowd);
        apex = right = left;
        apex_at = right_at = left_at;
        i = apex_at + 1;
        continue;
      }
    }
    if (area2(apex, left, new_left) <= 0.0) {  // the left side can swing in (or stay)
      if (apex == left || area2(apex, right, new_left) > 0.0) {
        left = new_left;
        left_at = i;
      } else {  // it would cross the right side: the right end is a corner
        turn(corners, right, crowd);
        apex = left = right;
        apex_at = left_at = right_at;
        i = apex_at + 1;
        continue;
      }
    }
    crowd.path("funnel", {left, apex, right}, false, "frontier");
    i++;
  }
  crowd.path("funnel", {});
  turn(corners, gates.back().first, crowd);
  return corners;
}

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

// The length of a path, with square roots by Newton's method.
double length(const std::vector<Point>& points) {
  double total = 0.0;
  for (std::size_t k = 0; k + 1 < points.size(); k++) {
    const Point& a = points[k];
    const Point& b = points[k + 1];
    total += square_root((b.first - a.first) * (b.first - a.first) + (b.second - a.second) * (b.second - a.second));
  }
  return total;
}

// The number to one decimal place, written the same way in every language.
std::string decimal(double value) {
  const int tenths = static_cast<int>(value * 10.0 + 0.5);
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

struct Agent {
  std::string name;
  int r, c;
};

void run(const Json& input, Tracer& t) {
  t.legend("target", "Goal");
  t.legend("frontier", "Funnel");
  t.legend("path", "Taut path");
  t.legend("visited", "Cells walked");
  t.legend("rejected", "Wall");
  std::vector<std::string> cells;
  for (const Json& row : input["map"].as_array()) cells.push_back(row.as_string());
  const int rows = static_cast<int>(cells.size()), cols = static_cast<int>(cells[0].size());
  Cell goal{0, 0};
  for (int r = rows - 1; r >= 0; r--)
    for (int c = cols - 1; c >= 0; c--)
      if (cell(cells, r, c) == 'G') goal = {r, c};
  std::vector<Agent> agents;
  for (char name : std::string("ABCDEF"))
    for (int r = 0; r < rows; r++)
      for (int c = 0; c < cols; c++)
        if (cell(cells, r, c) == name) agents.push_back({std::string(1, name), r, c});
  TracedGrid cost = t.grid("cost", Json(Json::Object{{"cells", input["map"]}}));
  TracedPlane crowd = t.plane(
      "crowd", Json(Json::Object{{"x_min", -0.5}, {"x_max", cols - 0.5}, {"y_min", -0.5}, {"y_max", rows - 0.5}}));
  for (int r = 0; r < rows; r++) {  // each run of wall cells along a row is one shaded rectangle
    int c = 0;
    while (c < cols) {
      if (cell(cells, r, c) != '#') {
        c++;
        continue;
      }
      int end = c;
      while (end + 1 < cols && cell(cells, r, end + 1) == '#') end++;
      const double y = rows - 1 - r, from = c - 0.5, to = end + 0.5;
      crowd.path("wall " + std::to_string(r + 1) + "." + std::to_string(c + 1),
                 {{from, y - 0.5}, {to, y - 0.5}, {to, y + 0.5}, {from, y + 0.5}}, false, "rejected", true);
      c = end + 1;
    }
  }
  const int goal_dot = crowd.add(goal.second, rows - 1 - goal.first, std::string("goal"), "diamond");
  crowd.mark(goal_dot, "target");
  std::vector<int> dots;
  for (const Agent& agent : agents) dots.push_back(crowd.add(agent.c, rows - 1 - agent.r, agent.name));
  cost.mark(goal.first, goal.second, "target");

  t.note("One breadth-first search, outwards from the goal, gives every cell its distance to the goal");
  const Table dist = distances(cells, goal, cost);
  int searched = 0;
  for (const auto& row : dist)
    for (int d : row)
      if (d >= 0) searched++;
  crowd.set_field(SHARP * cols, SHARP * rows, [&](double x, double y) {
    return static_cast<double>(
        at(dist, rows - 1 - std::min(rows - 1, static_cast<int>(y + 0.5)), std::min(cols - 1, static_cast<int>(x + 0.5))));
  });
  t.note("Each cell points to its nearest neighbour: the flow field");
  const Table arrow = flow(dist, cost);

  t.note("Every agent follows the arrow under it, all at once");
  std::vector<Cell> where;
  for (const Agent& agent : agents) where.emplace_back(agent.r, agent.c);
  std::vector<Cell> route = {where[0]};
  bool moving = true;
  int tick = 0;
  while (moving) {
    moving = false;
    tick++;
    for (std::size_t k = 0; k < agents.size(); k++) {
      const auto [r, c] = where[k];
      if (at(dist, r, c) > 0) {
        const int dr = STEPS[at(arrow, r, c)][0], dc = STEPS[at(arrow, r, c)][1];
        where[k] = {r + dr, c + dc};
        crowd.move(dots[k], c + dc, rows - 1 - (r + dr));
        moving = true;
        if (k == 0) route.push_back(where[k]);
      }
    }
    t.set("tick", tick);
  }

  TracedPlot chart = t.plot("cells searched", {"A* for each agent"}, "agents", "cells",
                            PlotOptions{.steps = {"A* for each agent"}});
  chart.reference("one flow field", searched);
  int total = 0;
  chart.add("A* for each agent", 0, 0);
  for (std::size_t k = 0; k < agents.size(); k++) {
    total += a_star(cells, {agents[k].r, agents[k].c}, goal);
    chart.add("A* for each agent", static_cast<double>(k + 1), total);
  }
  t.set("flow field cells", searched);
  t.set("A* cells", total);

  const std::string& name = agents[0].name;
  const int walked = static_cast<int>(route.size()) - 1;
  t.note("Agent " + name + " walked " + std::to_string(walked) + " steps along cell centres; pull that path tight");
  std::vector<Point> centres;
  for (const auto& [r, c] : route) centres.emplace_back(static_cast<double>(c), static_cast<double>(rows - 1 - r));
  crowd.path("cells walked", centres, false, "visited");
  const std::vector<Point> corners = funnel(portals(route, rows), crowd);
  const int bends = static_cast<int>(corners.size()) - 2;
  t.note("Taut path: " + std::to_string(bends) + (bends == 1 ? " corner, " : " corners, ") + decimal(length(corners)) +
         " long instead of " + std::to_string(walked));
}

ALGOVIZ_TOPIC("graphs/flow-field-pathfinding", run)

}  // namespace
