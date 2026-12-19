// RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
// point, finding the tree node nearest to it and taking one short step from that node towards the point.
// A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
// back through the parents.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Rectangle = std::vector<double>;  // x_min, y_min, x_max, y_max

// Newton's method, written out so that every language computes the same digits: start above the
// root and step down until the steps stop getting smaller.
double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  while (true) {
    const double closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

// One pair of opposite sides: narrow the interval of s for which a + s (b - a) lies between them.
// False if the interval becomes empty.
bool clip(double start, double delta, double low, double high, double& enter, double& leave) {
  if (delta == 0.0) {
    return !(start < low || start > high);  // parallel to these sides: inside them or outside
  }
  double first = (low - start) / delta;
  double second = (high - start) / delta;
  if (first > second) {
    std::swap(first, second);
  }
  if (first > enter) {
    enter = first;
  }
  if (second < leave) {
    leave = second;
  }
  return enter <= leave;
}

// Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
// each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
// when the two intervals and [0, 1] have a point in common.
bool crosses(double ax, double ay, double bx, double by, const Rectangle& box) {
  double enter = 0.0;
  double leave = 1.0;
  if (!clip(ax, bx - ax, box[0], box[2], enter, leave)) {
    return false;
  }
  return clip(ay, by - ay, box[1], box[3], enter, leave);
}

// A length rounded to one decimal place, for showing.
double one_place(double value) { return static_cast<int>(value * 10.0 + 0.5) / 10.0; }

// The tree being grown: every node is a point with a parent, and the start is node 0.
class Tree {
 public:
  Tree(TracedPlane& plane, const std::vector<Rectangle>& obstacles, const std::vector<double>& start,
       const std::vector<double>& goal, double step, double goal_radius, double goal_bias, Prng& prng, Tracer& t)
      : plane_(plane),
        obstacles_(obstacles),
        goal_(goal),
        step_(step),
        goal_radius_(goal_radius),
        goal_bias_(goal_bias),
        prng_(prng),
        t_(t),
        x{start[0]},
        y{start[1]},
        parent{-1} {
    for (std::size_t k = 0; k < obstacles.size(); k++) {
      const Rectangle& box = obstacles[k];
      plane.path("obstacle " + std::to_string(k + 1),
                 {{box[0], box[1]}, {box[2], box[1]}, {box[2], box[3]}, {box[0], box[3]}}, true, "visited");
    }
    point.push_back(plane.add(start[0], start[1], "start"));
    plane.mark(point[0], "pivot");
    goal_point_ = plane.add(goal[0], goal[1], "goal");
    plane.mark(goal_point_, "target");
  }

  // Extend the tree until a node is within reach of the goal. Returns that node, or -1 if the
  // samples run out. The first `detail` rounds show the sample and the nearest node.
  int grow(int max_samples, int detail) {
    for (int round = 0; round < max_samples; round++) {
      const bool detailed = samples < detail;
      const int node = extend(detailed);
      if (detailed) {
        t_.set("samples", samples);
      }
      if (node != -1 && reached(node)) {
        return node;
      }
      if (detailed && samples == detail) {
        hide_sample();
        t_.note("Every round is the same. From here on only the nodes that are added are shown");
      }
    }
    return -1;
  }

  // Take the sample and the last blocked step off the picture.
  void hide_sample() {
    if (probe_ != -1) {
      plane_.remove(probe_);
      probe_ = -1;
      if (blocked > 0) {
        plane_.path("blocked", {});
      }
    }
  }

  // The nodes from the start to a node, read back through the parents.
  std::vector<int> route(int node) const {
    std::vector<int> nodes;
    while (node != -1) {
      nodes.push_back(node);
      node = parent[static_cast<std::size_t>(node)];
    }
    std::reverse(nodes.begin(), nodes.end());
    return nodes;
  }

 private:
  TracedPlane& plane_;
  const std::vector<Rectangle>& obstacles_;
  std::vector<double> goal_;
  double step_;
  double goal_radius_;
  double goal_bias_;
  Prng& prng_;
  Tracer& t_;

 public:
  std::vector<double> x;
  std::vector<double> y;
  std::vector<int> parent;
  int samples = 0;
  int blocked = 0;
  std::vector<int> point;  // the plane's number for each node

 private:
  int goal_point_ = -1;
  int probe_ = -1;  // the plane's number for the sample being shown, once there is one

  // A random point of the plane, or, with probability `goal_bias`, the goal itself.
  std::pair<double, double> sample() {
    const bool towards_goal = prng_.next_double() < goal_bias_;
    if (towards_goal) {
      return {goal_[0], goal_[1]};
    }
    const double u = prng_.next_double();
    const double v = prng_.next_double();
    return {plane_.x_min() + u * (plane_.x_max() - plane_.x_min()), plane_.y_min() + v * (plane_.y_max() - plane_.y_min())};
  }

  // The node closest to a point, by comparing squared distances; the earliest of equals.
  int nearest(double px, double py) const {
    int best = 0;
    double best_distance = (x[0] - px) * (x[0] - px) + (y[0] - py) * (y[0] - py);
    for (std::size_t node = 1; node < x.size(); node++) {
      const double distance = (x[node] - px) * (x[node] - px) + (y[node] - py) * (y[node] - py);
      if (distance < best_distance) {
        best = static_cast<int>(node);
        best_distance = distance;
      }
    }
    return best;
  }

  // Whether the straight segment from a to b stays clear of every obstacle.
  bool free(double ax, double ay, double bx, double by) const {
    for (const Rectangle& box : obstacles_) {
      if (crosses(ax, ay, bx, by, box)) {
        return false;
      }
    }
    return true;
  }

  // One round: sample, find the nearest node, step towards the sample. Returns the new node, or
  // -1 if the step was blocked.
  int extend(bool detailed) {
    samples++;
    const std::pair<double, double> sampled = sample();
    const double sx = sampled.first;
    const double sy = sampled.second;
    const std::size_t near = static_cast<std::size_t>(nearest(sx, sy));
    if (detailed) {
      if (probe_ == -1) {
        probe_ = plane_.add(sx, sy, "sample", "diamond");
        plane_.mark(probe_, "active");
      } else {
        plane_.move(probe_, sx, sy);
      }
      plane_.pair(probe_, point[near]);
    }
    const double dx = sx - x[near];
    const double dy = sy - y[near];
    const double squared = dx * dx + dy * dy;
    if (squared == 0.0) {
      return -1;  // the sample is a node already
    }
    double nx = sx;
    double ny = sy;
    if (squared > step_ * step_) {
      const double scale = step_ / square_root(squared);
      nx = x[near] + dx * scale;
      ny = y[near] + dy * scale;
    }
    if (!free(x[near], y[near], nx, ny)) {
      blocked++;
      if (detailed) {
        plane_.path("blocked", {{x[near], y[near]}, {nx, ny}}, false, "frontier");
      }
      return -1;
    }
    x.push_back(nx);
    y.push_back(ny);
    parent.push_back(static_cast<int>(near));
    const int added = plane_.add(nx, ny);
    point.push_back(added);
    const int node = static_cast<int>(x.size()) - 1;
    plane_.path("edge " + std::to_string(node), {{x[near], y[near]}, {nx, ny}}, false, "tree");
    return node;
  }

  bool reached(int node) const {
    const double dx = x[static_cast<std::size_t>(node)] - goal_[0];
    const double dy = y[static_cast<std::size_t>(node)] - goal_[1];
    return dx * dx + dy * dy <= goal_radius_ * goal_radius_;
  }
};

std::vector<double> reals(const Json& list) {
  std::vector<double> values;
  for (const Json& value : list.as_array()) {
    values.push_back(value.as_double());
  }
  return values;
}

// Grow a tree for the input's map and return the route found (empty if there is none).
std::vector<int> plan(const Json& input, Tracer& t) {
  t.legend("visited", "Obstacle");
  t.legend("tree", "Tree");
  t.legend("pivot", "Start");
  t.legend("target", "Goal");
  t.legend("active", "Sample");
  t.legend("frontier", "Blocked step");
  t.legend("path", "Route");
  TracedPlane plane = t.plane("space", input["plane"]);
  std::vector<Rectangle> obstacles;
  for (const Json& box : input["obstacles"].as_array()) {
    obstacles.push_back(reals(box));
  }
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Tree tree(plane, obstacles, reals(input["start"]), reals(input["goal"]), input["step"].as_double(),
            input["goal_radius"].as_double(), input["goal_bias"].as_double(), prng, t);
  const int last = tree.grow(static_cast<int>(input["max_samples"].as_int()), static_cast<int>(input["detail"].as_int()));
  tree.hide_sample();
  t.set("samples", tree.samples);
  t.set("nodes", static_cast<int>(tree.x.size()));
  t.set("blocked steps", tree.blocked);
  if (last == -1) {
    t.note("No node came within reach of the goal in " + std::to_string(tree.samples) +
           " samples: that is no proof that there is no route");
    return {};
  }
  const std::vector<int> nodes = tree.route(last);
  double length = 0.0;
  std::vector<std::pair<double, double>> line;
  std::vector<int> points;
  for (std::size_t k = 0; k < nodes.size(); k++) {
    const std::size_t node = static_cast<std::size_t>(nodes[k]);
    line.emplace_back(tree.x[node], tree.y[node]);
    if (k > 0) {
      const std::size_t before = static_cast<std::size_t>(nodes[k - 1]);
      const double dx = tree.x[node] - tree.x[before];
      const double dy = tree.y[node] - tree.y[before];
      length += square_root(dx * dx + dy * dy);
      points.push_back(tree.point[node]);
    }
  }
  plane.path("route", line, false, "path");
  plane.mark_all(points, "path");
  t.set("route length", one_place(length));
  t.note("A node is within reach of the goal after " + std::to_string(tree.samples) +
         " samples. Its parents lead back to the start: a route of " + std::to_string(nodes.size() - 1) + " steps");
  return nodes;
}

void run(const Json& input, Tracer& t) { plan(input, t); }

ALGOVIZ_TOPIC("game-search/rrt-motion-planning", run)

}  // namespace
