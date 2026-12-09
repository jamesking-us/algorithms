// Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
// treats a far-away square as one body.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Body names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

std::pair<double, double> at(int x, int y) { return {static_cast<double>(x), static_cast<double>(y)}; }

// A square of the plane, x <= px < x + size and y <= py < y + size, with the total mass of the bodies in it and
// their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at most one body; a
// square that has split holds none itself, and its four children cover it. Squares refer to each other by number.
struct Square {
  int x;
  int y;
  int size;
  int body = -1;
  long long mass = 0;
  long long mass_x = 0;
  long long mass_y = 0;
  std::vector<int> children;

  std::vector<std::pair<double, double>> corners() const {
    return {at(x, y), at(x + size, y), at(x + size, y + size), at(x, y + size)};
  }

  bool holds(int px, int py) const { return x <= px && px < x + size && y <= py && py < y + size; }
};

class BarnesHut {
 public:
  BarnesHut(Tracer& t, TracedPlane& plane, std::vector<int> xs, std::vector<int> ys, std::vector<int> masses, int size)
      : t_(t), plane_(plane), xs_(std::move(xs)), ys_(std::move(ys)), masses_(std::move(masses)) {
    new_square(0, 0, size);
  }

  // Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf that
  // already holds a body splits, and both carry on down until they are apart.
  void insert(int b) {
    int square = 0;
    while (true) {
      add_mass(square, b);
      if (!squares_[square].children.empty()) {
        square = squares_[square].children[quadrant(square, b)];
      } else if (squares_[square].body == -1) {
        squares_[square].body = b;
        return;
      } else {
        split(square);
        square = squares_[square].children[quadrant(square, b)];
      }
    }
  }

  // The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
  // far-away square standing in for all its bodies at their centre of mass.
  std::pair<double, double> force(int target, double theta, double arrow) {
    target_ = target;
    theta_ = theta;
    arrow_ = arrow;
    ax_ = 0.0;
    ay_ = 0.0;
    interactions_ = 0;
    visit(0);
    return {ax_, ay_};
  }

 private:
  int new_square(int x, int y, int size) {
    squares_.push_back(Square{x, y, size, -1, 0, 0, 0, {}});
    const int number = static_cast<int>(squares_.size()) - 1;
    draw("square", number, "rejected");
    return number;
  }

  // Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree.
  void draw(const std::string& kind, int square, const std::string& state) {
    plane_.path(kind + " " + std::to_string(square), squares_[square].corners(), true, state);
  }

  // Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
  int quadrant(int square, int b) const {
    const Square& s = squares_[square];
    const int half = s.size / 2;
    const int east = xs_[b] >= s.x + half ? 1 : 0;
    const int north = ys_[b] >= s.y + half ? 2 : 0;
    return east + north;
  }

  void add_mass(int square, int b) {
    squares_[square].mass += masses_[b];
    squares_[square].mass_x += static_cast<long long>(masses_[b]) * xs_[b];
    squares_[square].mass_y += static_cast<long long>(masses_[b]) * ys_[b];
  }

  void split(int square) {
    const int half = squares_[square].size / 2;
    for (int k = 0; k < 4; k++) {
      const int child = new_square(squares_[square].x + half * (k % 2), squares_[square].y + half * (k / 2), half);
      squares_[square].children.push_back(child);
    }
    const int old = squares_[square].body;
    squares_[square].body = -1;
    const int child = squares_[square].children[quadrant(square, old)];
    squares_[child].body = old;
    add_mass(child, old);
    t_.set("squares", static_cast<int>(squares_.size()));
  }

  void visit(int square) {
    const Square& s = squares_[square];
    if (s.mass == 0 || s.body == target_) return;  // an empty square pulls nothing, and the target not itself
    const int tx = xs_[target_];
    const int ty = ys_[target_];
    if (s.body >= 0) {
      const int b = s.body;
      pull(masses_[b], static_cast<double>(xs_[b] - tx), static_cast<double>(ys_[b] - ty));
      plane_.mark(b, "visited");
      trace_pull();
      return;
    }
    const double cx = static_cast<double>(s.mass_x) / static_cast<double>(s.mass);
    const double cy = static_cast<double>(s.mass_y) / static_cast<double>(s.mass);
    const double dx = cx - tx;
    const double dy = cy - ty;
    const double d2 = dx * dx + dy * dy;
    const double side = s.size;
    // Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
    // target is always opened: its centre of mass includes the target itself.
    if (!s.holds(tx, ty) && side * side < theta_ * theta_ * d2) {
      pull(s.mass, dx, dy);
      draw("group", square, "done");
      std::vector<int> inside;
      collect(square, inside);
      plane_.mark_all(inside, "tree");
      const int centre = plane_.add(cx, cy, std::nullopt, "diamond");
      plane_.mark(centre, "done");
      trace_pull();
      return;
    }
    draw("opened", square, "frontier");
    for (int child : s.children) visit(child);
  }

  void pull(long long mass, double dx, double dy) {
    const double d2 = dx * dx + dy * dy;
    ax_ += static_cast<double>(mass) * dx / d2;
    ay_ += static_cast<double>(mass) * dy / d2;
    interactions_++;
  }

  void trace_pull() {
    const double tx = xs_[target_];
    const double ty = ys_[target_];
    const double hx = tx + arrow_ * ax_;
    const double hy = ty + arrow_ * ay_;
    plane_.path("force", {{tx, ty}, {hx, hy}}, false, "path");
    t_.set("interactions", interactions_);
  }

  // The bodies in a square, untraced, in tree order.
  void collect(int square, std::vector<int>& out) const {
    const Square& s = squares_[square];
    if (s.body >= 0) out.push_back(s.body);
    for (int child : s.children) collect(child, out);
  }

  Tracer& t_;
  TracedPlane& plane_;
  std::vector<int> xs_;
  std::vector<int> ys_;
  std::vector<int> masses_;
  std::vector<Square> squares_;
  int target_ = 0;
  double theta_ = 0.0;
  double arrow_ = 0.0;
  double ax_ = 0.0;
  double ay_ = 0.0;
  int interactions_ = 0;
};

void run(const Json& input, Tracer& t) {
  const int size = static_cast<int>(input["size"].as_int());
  TracedPlane plane = t.plane("plane", Json(Json::Object{{"x_min", 0}, {"x_max", size}, {"y_min", 0}, {"y_max", size}}));
  t.legend("active", "Target");
  t.legend("visited", "Pulls directly");
  t.legend("tree", "Pulls as a group");
  t.legend("frontier", "Opened");
  t.legend("done", "Centre of mass");
  std::vector<int> xs;
  std::vector<int> ys;
  std::vector<int> masses;
  for (const Json& body : input["bodies"].as_array()) {
    xs.push_back(static_cast<int>(body[0].as_int()));
    ys.push_back(static_cast<int>(body[1].as_int()));
    masses.push_back(static_cast<int>(body[2].as_int()));
  }
  const int n = static_cast<int>(xs.size());
  const int target = static_cast<int>(input["target"].as_int());
  const double theta = input["theta"].as_double();
  t.set("theta", theta);
  BarnesHut tree(t, plane, xs, ys, masses, size);
  for (int b = 0; b < n; b++) {
    // past 26 bodies the labels would crowd the picture
    std::optional<std::string> label;
    if (n <= 26) label = name(b) + " (" + std::to_string(masses[b]) + ")";
    plane.add(xs[b], ys[b], label);
    tree.insert(b);
  }
  plane.mark(target, "active");
  t.set("direct sum", n - 1);
  const double arrow = input["arrow"].as_double();
  double ex = 0.0;
  double ey = 0.0;
  for (int b = 0; b < n; b++) {  // the exact sum over every other body, for comparison
    if (b == target) continue;
    const double dx = xs[b] - xs[target];
    const double dy = ys[b] - ys[target];
    const double d2 = dx * dx + dy * dy;
    ex += masses[b] * dx / d2;
    ey += masses[b] * dy / d2;
  }
  const double tx = xs[target];
  const double ty = ys[target];
  const double hx = tx + arrow * ex;
  const double hy = ty + arrow * ey;
  plane.path("exact", {{tx, ty}, {hx, hy}}, false, "pivot");
  t.set("exact x", ex);
  t.set("exact y", ey);
  t.set("interactions", 0);
  const auto [ax, ay] = tree.force(target, theta, arrow);
  t.set("force x", ax);
  t.set("force y", ay);
}

ALGOVIZ_TOPIC("simulation/barnes-hut", run)

}  // namespace
