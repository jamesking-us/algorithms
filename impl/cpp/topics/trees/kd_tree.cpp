// A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/fmath.hpp"
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int X = 0;
constexpr int Y = 1;
constexpr int kSteps = 36;  // corners of the polygon drawn for a circle
const double kTurn = 6.283185307179586 / kSteps;

using Box = std::array<int, 4>;  // x_lo, y_lo, x_hi, y_hi
using Line = std::vector<std::pair<double, double>>;

// A position in the plane.
std::pair<double, double> at(int x, int y) { return {static_cast<double>(x), static_cast<double>(y)}; }

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
Line circle(double cx, double cy, double px, double py) {
  const double dx = px - cx;
  const double dy = py - cy;
  Line corners;
  for (int k = 0; k < kSteps; k++) {
    const double c = fmath::cos(k * kTurn);
    const double s = fmath::sin(k * kTurn);
    corners.emplace_back(cx + (dx * c - dy * s), cy + (dx * s + dy * c));
  }
  return corners;
}

// Points in a 2-d tree. A node at even depth splits its cell with a vertical line through its
// point and compares x; a node at odd depth splits with a horizontal line and compares y. Points
// on the low side of the line (equal coordinates included) are in the left subtree, points on
// the high side in the right subtree.
class KdTree {
 public:
  KdTree(Tracer& t, TracedPlane& plane, std::vector<int> xs, std::vector<int> ys)
      : t_(t), plane_(plane), xs_(std::move(xs)), ys_(std::move(ys)), nodes_(t.nodes("tree", "tree")) {}

  int coord(int p, int axis) const { return axis == X ? xs_[p] : ys_[p]; }

  // -- building ---------------------------------------------------------------------

  // Build the tree over the points. `box` is the plane: x_lo, y_lo, x_hi, y_hi.
  void build(const std::vector<int>& points, const Box& box) {
    root_ = build(points, 0, box, nullptr, "");
    nodes_.pointer("root", root_);
  }

  // -- nearest neighbour ------------------------------------------------------------

  // The point nearest to (qx, qy), which is point `q` of the plane. Squared distances only.
  int nearest(int q, int qx, int qy) {
    best_ = -1;
    best_d2_ = 0;
    nearest(root_, q, qx, qy);
    nodes_.drop("cur");
    return best_;
  }

  // -- range search -----------------------------------------------------------------

  // Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
  std::vector<int> search(const Box& box) {
    std::vector<int> found;
    search(root_, box, found);
    nodes_.drop("cur");
    return found;
  }

 private:
  // Make the subtree for the points in one cell and hang it from `parent` on `side`.
  TracedNode* build(const std::vector<int>& points, int depth, const Box& box, TracedNode* parent,
                    const std::string& side) {
    if (points.empty()) return nullptr;
    const int axis = depth % 2;
    plane_.mark_all(points, "frontier");
    // The median in this coordinate; ties are broken by the other coordinate, then by number.
    std::vector<int> ordered = points;
    std::sort(ordered.begin(), ordered.end(), [&](int a, int b) {
      return std::make_tuple(coord(a, axis), coord(a, 1 - axis), a) < std::make_tuple(coord(b, axis), coord(b, 1 - axis), b);
    });
    const std::size_t middle = ordered.size() / 2;
    const int p = ordered[middle];
    plane_.mark(p, "pivot");
    const auto [x_lo, y_lo, x_hi, y_hi] = box;
    Line line;
    Box low_box;
    Box high_box;
    if (axis == X) {
      line = {at(xs_[p], y_lo), at(xs_[p], y_hi)};
      low_box = {x_lo, y_lo, xs_[p], y_hi};
      high_box = {xs_[p], y_lo, x_hi, y_hi};
    } else {
      line = {at(x_lo, ys_[p]), at(x_hi, ys_[p])};
      low_box = {x_lo, y_lo, x_hi, ys_[p]};
      high_box = {x_lo, ys_[p], x_hi, y_hi};
    }
    plane_.path("split " + name(p), line);

    TracedNode* node = nodes_.create(p, name(p));
    node->note(axis == X ? "x" : "y");
    point_.push_back(p);
    axis_.push_back(axis);
    line_.push_back(line);
    if (parent != nullptr) parent->set_child(side, node);
    plane_.mark(p, "done");

    build(std::vector<int>(ordered.begin(), ordered.begin() + static_cast<long>(middle)), depth + 1, low_box, node, "left");
    build(std::vector<int>(ordered.begin() + static_cast<long>(middle) + 1, ordered.end()), depth + 1, high_box, node,
          "right");
    return node;
  }

  int distance2(int p, int qx, int qy) const {
    const int dx = xs_[p] - qx;
    const int dy = ys_[p] - qy;
    return dx * dx + dy * dy;
  }

  void nearest(TracedNode* node, int q, int qx, int qy) {
    if (node == nullptr) return;
    const int p = point_[node->id()];
    const int axis = axis_[node->id()];
    nodes_.pointer("cur", node);
    plane_.pair(q, p);
    const int d2 = distance2(p, qx, qy);
    measured_++;
    t_.set("measured", measured_);
    if (best_ < 0 || d2 < best_d2_) {
      if (best_ >= 0) plane_.mark(best_, "visited");
      best_ = p;
      best_d2_ = d2;
      plane_.mark(p, "path");
      plane_.path("best", {at(qx, qy), at(xs_[p], ys_[p])}, false, "path");
      plane_.path("reach", circle(qx, qy, xs_[p], ys_[p]), true, "frontier");
      t_.set("best", name(p));
      t_.set("best d²", d2);
    } else {
      plane_.mark(p, "visited");
    }
    node->mark("visited");

    // Search the side of the line the query is on first: the best is most likely there.
    const int gap = (axis == X ? qx : qy) - coord(p, axis);
    TracedNode* nearer = gap < 0 ? node->left() : node->right();
    TracedNode* farther = gap < 0 ? node->right() : node->left();
    nearest(nearer, q, qx, qy);
    if (farther == nullptr) return;
    // The far side can only hold a nearer point if the line is nearer than the best so far.
    nodes_.pointer("cur", node);
    plane_.path("split " + name(p), line_[node->id()], false, "active");
    const std::string distance = std::to_string(std::abs(gap));
    if (gap * gap < best_d2_) {
      t_.note("The line through " + name(p) + " is " + distance + " away: " + distance + "² = " + std::to_string(gap * gap) +
              " < " + std::to_string(best_d2_) + ", the best d², so a nearer point may lie beyond it");
      plane_.path("split " + name(p), line_[node->id()]);
      nearest(farther, q, qx, qy);
    } else {
      t_.note("The line through " + name(p) + " is " + distance + " away: " + distance + "² = " + std::to_string(gap * gap) +
              " ≥ " + std::to_string(best_d2_) + ", the best d², so skip everything beyond it");
      plane_.path("split " + name(p), line_[node->id()]);
      prune(farther);
    }
  }

  void search(TracedNode* node, const Box& box, std::vector<int>& found) {
    if (node == nullptr) return;
    const int p = point_[node->id()];
    const int axis = axis_[node->id()];
    const auto [x_lo, y_lo, x_hi, y_hi] = box;
    nodes_.pointer("cur", node);
    plane_.probe(p);
    measured_++;
    t_.set("measured", measured_);
    if (x_lo <= xs_[p] && xs_[p] <= x_hi && y_lo <= ys_[p] && ys_[p] <= y_hi) {
      found.push_back(p);
      plane_.mark(p, "path");
      node->mark("path");
      t_.set("found", static_cast<int>(found.size()));
    } else {
      plane_.mark(p, "visited");
      node->mark("visited");
    }
    // The left subtree is on the low side of the line, the right subtree on the high side.
    const int c = coord(p, axis);
    const int lo = axis == X ? x_lo : y_lo;
    const int hi = axis == X ? x_hi : y_hi;
    if (lo <= c) {
      search(node->left(), box, found);
    } else {
      prune(node->left());
    }
    if (c <= hi) {
      search(node->right(), box, found);
    } else {
      prune(node->right());
    }
  }

  // Skip a whole subtree: none of its points is looked at.
  void prune(TracedNode* node) {
    if (node == nullptr) return;
    std::vector<int> skipped;
    collect(node, skipped);
    nodes_.pointer("cur", node);
    node->mark("rejected");
    plane_.mark_all(skipped, "rejected");
    pruned_ += static_cast<int>(skipped.size());
    t_.set("skipped", pruned_);
  }

  // The points of a subtree, untraced.
  void collect(TracedNode* node, std::vector<int>& out) const {
    if (node == nullptr) return;
    out.push_back(point_[node->id()]);
    collect(node->left(), out);
    collect(node->right(), out);
  }

  Tracer& t_;
  TracedPlane& plane_;
  std::vector<int> xs_;
  std::vector<int> ys_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> point_;  // the point each node holds, by node number
  std::vector<int> axis_;   // the coordinate each node compares
  std::vector<Line> line_;  // each node's splitting line, for drawing
  int measured_ = 0;
  int pruned_ = 0;
  int best_ = -1;
  int best_d2_ = 0;
};

void run(const Json& input, Tracer& t) {
  const Json& spec = input["plane"];
  TracedPlane plane = t.plane("plane", spec);
  std::vector<int> xs;
  std::vector<int> ys;
  for (const Json& point : input["points"].as_array()) {
    xs.push_back(static_cast<int>(point[0].as_int()));
    ys.push_back(static_cast<int>(point[1].as_int()));
  }
  std::vector<int> points;
  for (std::size_t i = 0; i < xs.size(); i++) points.push_back(plane.add(xs[i], ys[i], name(static_cast<int>(i))));
  KdTree tree(t, plane, xs, ys);
  tree.build(points, {static_cast<int>(spec["x_min"].as_int()), static_cast<int>(spec["y_min"].as_int()),
                      static_cast<int>(spec["x_max"].as_int()), static_cast<int>(spec["y_max"].as_int())});
  t.set("points", static_cast<int>(points.size()));

  if (input.contains("nearest")) {
    const int qx = static_cast<int>(input["nearest"][0].as_int());
    const int qy = static_cast<int>(input["nearest"][1].as_int());
    plane.mark_all(points, "idle");
    const int q = plane.add(qx, qy, "q", "diamond");
    plane.mark(q, "target");
    tree.nearest(q, qx, qy);
  }
  if (input.contains("range")) {
    const Box box = {static_cast<int>(input["range"][0].as_int()), static_cast<int>(input["range"][1].as_int()),
                     static_cast<int>(input["range"][2].as_int()), static_cast<int>(input["range"][3].as_int())};
    plane.mark_all(points, "idle");
    plane.path("range", {at(box[0], box[1]), at(box[2], box[1]), at(box[2], box[3]), at(box[0], box[3])}, true, "target");
    tree.search(box);
  }
}

ALGOVIZ_TOPIC("trees/kd-tree", run)

}  // namespace
