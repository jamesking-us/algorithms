// Ray tracing with a bounding-volume hierarchy, in two dimensions.
//
// A ray is cast from the eye through each point of a screen, and the question is always the same: which
// shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
// in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
// cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
// rectangles.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kTau = 6.283185307179586;
constexpr int kSides = 16;      // a circle is drawn as a polygon of this many sides
constexpr double kFar = 1.0e30;  // further than any ray travels

using Box = std::array<double, 4>;     // x0, y0, x1, y1
using Circle = std::array<double, 3>;  // centre x, centre y, radius

// The square root by Newton's iteration, written out so that all four languages get the same digits.
// In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 60; i++) root = (root + value / root) / 2.0;
  return root;
}

// How far along the ray from (ox, oy) in direction (dx, dy) it enters the box, in units of the direction's
// length; -1 if it misses. The slab test: the ray is inside the box while it is between the two vertical
// sides and between the two horizontal sides at once.
double enters_box(const Box& box, double ox, double oy, double dx, double dy) {
  double near = 0.0;
  double far = kFar;
  for (int axis = 0; axis < 2; axis++) {
    const double low = box[static_cast<std::size_t>(axis)];
    const double high = box[static_cast<std::size_t>(axis + 2)];
    const double o = axis == 0 ? ox : oy;
    const double d = axis == 0 ? dx : dy;
    if (d == 0.0) {
      if (o < low || o > high) return -1.0;
    } else {
      double first = (low - o) / d;
      double second = (high - o) / d;
      if (first > second) std::swap(first, second);
      if (first > near) near = first;
      if (second < far) far = second;
    }
    if (near > far) return -1.0;
  }
  return near;
}

// How far along the ray it first meets the circle; -1 if it never does. The points of the ray at
// distance t are on the circle where a quadratic in t is zero.
double hits_circle(const Circle& circle, double ox, double oy, double dx, double dy) {
  const double fx = ox - circle[0];
  const double fy = oy - circle[1];
  const double a = dx * dx + dy * dy;
  const double b = 2.0 * (fx * dx + fy * dy);
  const double c = fx * fx + fy * fy - circle[2] * circle[2];
  const double discriminant = b * b - 4.0 * a * c;
  if (discriminant < 0.0) return -1.0;
  const double root = square_root(discriminant);
  double t = (-b - root) / (2.0 * a);
  if (t < 0.0) t = (-b + root) / (2.0 * a);  // the eye is inside the circle
  return t >= 0.0 ? t : -1.0;
}

// How far along the ray it leaves the picture, for drawing a ray that hits nothing.
double leaves_at(const Box& world, double ox, double oy, double dx, double dy) {
  double far = kFar;
  for (int axis = 0; axis < 2; axis++) {
    const double low = world[static_cast<std::size_t>(axis)];
    const double high = world[static_cast<std::size_t>(axis + 2)];
    const double o = axis == 0 ? ox : oy;
    const double d = axis == 0 ? dx : dy;
    if (d != 0.0) {
      const double first = (low - o) / d;
      double second = (high - o) / d;
      if (first > second) second = first;
      if (second < far) far = second;
    }
  }
  return far < kFar ? far : 0.0;
}

// A binary tree of boxes over the circles. Every leaf holds one circle.
class Hierarchy {
 public:
  Hierarchy(const std::vector<Circle>& circles, const std::string& split, TracedPlane& plane, Tracer& t)
      : circles_(circles), split_(split), plane_(plane), t_(t), nodes_(t.nodes("hierarchy", "tree")) {
    std::vector<int> all;
    for (int i = 0; i < static_cast<int>(circles.size()); i++) all.push_back(i);
    root_ = build(all, 1);
  }

  int box_tests = 0;
  int circle_tests = 0;
  int depth = 0;  // boxes on the longest way down

  // The first circle the ray hits and how far along, or (-1, -1). With `follow`, every test is shown.
  std::pair<int, double> trace(double ox, double oy, double dx, double dy, bool follow) {
    int best = -1;
    double best_t = -1.0;
    std::vector<TracedNode*> stack = {root_};
    std::vector<TracedNode*> marked;
    bool told = false;
    while (!stack.empty()) {
      TracedNode* node = stack.back();
      stack.pop_back();
      box_tests++;
      const double entry = enters_box(box_[index(node)], ox, oy, dx, dy);
      const bool skip = entry < 0.0 || (best >= 0 && entry > best_t);
      if (follow) {
        marked.push_back(node);
        nodes_.pointer("testing", node);
        if (skip) {
          node->mark("target");
          draw_box(node, "target");
          if (entry >= 0.0 && !told) {
            told = true;
            t_.note("The ray enters this box only after its hit on circle " + std::to_string(best) +
                    ": nothing inside can be nearer");
          }
        } else {
          node->mark("visited");
          draw_box(node, "visited");
        }
      }
      if (skip) continue;
      const int circle = leaf_[index(node)];
      if (circle >= 0) {
        circle_tests++;
        const double hit = hits_circle(circles_[static_cast<std::size_t>(circle)], ox, oy, dx, dy);
        if (hit >= 0.0 && (best < 0 || hit < best_t)) {
          best = circle;
          best_t = hit;
          if (follow) node->mark("done");
        }
        continue;
      }
      TracedNode* left = node->children()[0];
      TracedNode* right = node->children()[1];
      // Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
      if (along(left, ox, oy, dx, dy) <= along(right, ox, oy, dx, dy)) {
        stack.push_back(right);
        stack.push_back(left);
      } else {
        stack.push_back(left);
        stack.push_back(right);
      }
    }
    if (follow) {
      nodes_.drop("testing");
      t_.set("boxes tested for the followed ray", static_cast<int>(marked.size()));
      for (TracedNode* node : marked) {
        node->mark("idle");
        draw_box(node, "frontier");
      }
    }
    return {best, best_t};
  }

 private:
  static std::size_t index(const TracedNode* node) { return static_cast<std::size_t>(node->id()); }

  // The smallest upright box round the given circles.
  Box bounds(const std::vector<int>& members) const {
    Box box = {kFar, kFar, -kFar, -kFar};
    for (const int i : members) {
      const Circle& c = circles_[static_cast<std::size_t>(i)];
      box = {std::min(box[0], c[0] - c[2]), std::min(box[1], c[1] - c[2]), std::max(box[2], c[0] + c[2]),
             std::max(box[3], c[1] + c[2])};
    }
    return box;
  }

  void draw_box(const TracedNode* node, const std::string& state) {
    const Box& b = box_[index(node)];
    plane_.path("box " + std::to_string(node->id()), {{b[0], b[1]}, {b[2], b[1]}, {b[2], b[3]}, {b[0], b[3]}}, true,
                state);
  }

  // Box the given circles, then split them in two along the axis their centres spread furthest on.
  TracedNode* build(const std::vector<int>& members, int level) {
    if (level > depth) depth = level;
    const int count = static_cast<int>(members.size());
    TracedNode* node = nullptr;
    if (count == 1) {
      node = nodes_.create(members[0], "c" + std::to_string(members[0]));
    } else {
      node = nodes_.create(count, std::to_string(count));
    }
    box_.push_back(bounds(members));
    leaf_.push_back(count == 1 ? members[0] : -1);
    draw_box(node, "frontier");
    if (count > 1) {
      double x_low = kFar, x_high = -kFar, y_low = kFar, y_high = -kFar;
      for (const int i : members) {
        const Circle& c = circles_[static_cast<std::size_t>(i)];
        x_low = std::min(x_low, c[0]);
        x_high = std::max(x_high, c[0]);
        y_low = std::min(y_low, c[1]);
        y_high = std::max(y_high, c[1]);
      }
      const std::size_t axis = x_high - x_low >= y_high - y_low ? 0 : 1;
      std::vector<int> ordered = members;
      std::sort(ordered.begin(), ordered.end(), [&](int p, int q) {
        const double at_p = circles_[static_cast<std::size_t>(p)][axis];
        const double at_q = circles_[static_cast<std::size_t>(q)][axis];
        return at_p != at_q ? at_p < at_q : p < q;
      });
      int cut = count / 2;         // the median: half the circles on each side
      if (split_ == "midpoint") {  // cut space in half instead, whatever that does to the counts
        const double low = circles_[static_cast<std::size_t>(ordered.front())][axis];
        const double high = circles_[static_cast<std::size_t>(ordered.back())][axis];
        const double middle = (low + high) / 2.0;
        int below = 0;
        for (const int i : ordered) {
          if (circles_[static_cast<std::size_t>(i)][axis] < middle) below++;
        }
        if (below > 0 && below < count) cut = below;
      }
      const std::vector<int> first(ordered.begin(), ordered.begin() + cut);
      const std::vector<int> second(ordered.begin() + cut, ordered.end());
      TracedNode* left = build(first, level + 1);
      TracedNode* right = build(second, level + 1);
      node->set_children({left, right});
    }
    return node;
  }

  // How far along the ray's direction the centre of the node's box lies.
  double along(const TracedNode* node, double ox, double oy, double dx, double dy) const {
    const Box& b = box_[index(node)];
    return ((b[0] + b[2]) / 2.0 - ox) * dx + ((b[1] + b[3]) / 2.0 - oy) * dy;
  }

  const std::vector<Circle>& circles_;
  std::string split_;
  TracedPlane& plane_;
  Tracer& t_;
  TracedNodes nodes_;
  std::vector<Box> box_;   // by node number
  std::vector<int> leaf_;  // the circle in a leaf; -1 for an inner node
  TracedNode* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Bounding box");
  t.legend("visited", "Box the ray enters");
  t.legend("target", "Box ruled out: subtree skipped");
  t.legend("done", "Circle hit");
  t.legend("path", "Ray");
  std::vector<Circle> circles;
  for (const Json& circle : input["circles"].as_array()) {
    circles.push_back({circle[0].as_double(), circle[1].as_double(), circle[2].as_double()});
  }
  TracedPlane plane = t.plane("scene", input["plane"]);
  for (int i = 0; i < static_cast<int>(circles.size()); i++) {
    const Circle& c = circles[static_cast<std::size_t>(i)];
    std::vector<std::pair<double, double>> outline;
    for (int k = 0; k < kSides; k++) {
      const double x = c[0] + c[2] * fmath::cos(kTau * k / kSides);
      const double y = c[1] + c[2] * fmath::sin(kTau * k / kSides);
      outline.emplace_back(x, y);
    }
    plane.path("circle " + std::to_string(i), outline, true);
  }
  const double ox = input["eye"][0].as_double();
  const double oy = input["eye"][1].as_double();
  plane.add(ox, oy, "eye", "diamond");
  const double sx0 = input["screen"][0][0].as_double();
  const double sy0 = input["screen"][0][1].as_double();
  const double sx1 = input["screen"][1][0].as_double();
  const double sy1 = input["screen"][1][1].as_double();
  plane.path("screen", {{sx0, sy0}, {sx1, sy1}});
  Hierarchy hierarchy(circles, input["split"].as_string(), plane, t);
  t.set("depth of the tree", hierarchy.depth);
  const int rays = static_cast<int>(input["rays"].as_int());
  const Box world = {input["plane"]["x_min"].as_double(), input["plane"]["y_min"].as_double(),
                     input["plane"]["x_max"].as_double(), input["plane"]["y_max"].as_double()};
  TracedPlot chart = t.plot("tests", {"with the hierarchy", "one by one"}, "ray", "tests");
  const int followed = static_cast<int>(input["follow"].as_int());
  const int count = static_cast<int>(circles.size());
  if (followed >= 0) {
    const double dx = sx0 + (sx1 - sx0) * followed / (rays - 1) - ox;
    const double dy = sy0 + (sy1 - sy0) * followed / (rays - 1) - oy;
    t.note("Follow ray " + std::to_string(followed) +
           " down the tree: test a box, and go inside only if the ray enters it");
    const double reach = leaves_at(world, ox, oy, dx, dy);
    plane.path("ray " + std::to_string(followed), {{ox, oy}, {ox + dx * reach, oy + dy * reach}}, false, "path");
    hierarchy.trace(ox, oy, dx, dy, true);
    hierarchy.box_tests = 0;  // this ray is traced again in its turn
    hierarchy.circle_tests = 0;
  }
  for (int ray = 0; ray < rays; ray++) {  // one ray through each point of the screen
    const double dx = sx0 + (sx1 - sx0) * ray / (rays - 1) - ox;
    const double dy = sy0 + (sy1 - sy0) * ray / (rays - 1) - oy;
    const int before = hierarchy.box_tests + hierarchy.circle_tests;
    const std::pair<int, double> found = hierarchy.trace(ox, oy, dx, dy, false);
    const double reach = found.first >= 0 ? found.second : leaves_at(world, ox, oy, dx, dy);
    plane.path("ray " + std::to_string(ray), {{ox, oy}, {ox + dx * reach, oy + dy * reach}}, false, "path");
    if (found.first >= 0) plane.add(ox + dx * reach, oy + dy * reach);
    chart.add("with the hierarchy", ray, hierarchy.box_tests + hierarchy.circle_tests - before);
    chart.add("one by one", ray, count);
    t.set("box tests", hierarchy.box_tests);
    t.set("circle tests", hierarchy.circle_tests);
    t.set("one by one would test", (ray + 1) * count);
  }
}

ALGOVIZ_TOPIC("geometry/ray-tracing-bvh", run)

}  // namespace
