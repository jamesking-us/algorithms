// A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Box = std::array<int, 4>;  // x_lo, y_lo, x_hi, y_hi

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// A position in the plane.
std::pair<double, double> at(int x, int y) { return {static_cast<double>(x), static_cast<double>(y)}; }

// A square of the plane: x <= px < x + size and y <= py < y + size. A leaf holds up to
// `capacity` points. A square that has split holds none itself: its four children, south-west,
// south-east, north-west and north-east, cover it exactly. Squares refer to each other by number.
struct Square {
  int x;
  int y;
  int size;
  int depth;
  std::vector<int> points;
  std::vector<int> children;

  std::vector<std::pair<double, double>> corners() const {
    return {at(x, y), at(x + size, y), at(x + size, y + size), at(x, y + size)};
  }
};

class Quadtree {
 public:
  Quadtree(Tracer& t, TracedPlane& plane, std::vector<int> xs, std::vector<int> ys, int size, int capacity)
      : t_(t), plane_(plane), xs_(std::move(xs)), ys_(std::move(ys)), capacity_(capacity) {
    new_square(0, 0, size, 0);
  }

  // Walk down to the leaf whose square holds the point; split it while it is full.
  void insert(int p) {
    int square = 0;
    while (!squares_[square].children.empty()) square = squares_[square].children[quadrant(square, p)];
    draw(square, "active");
    while (static_cast<int>(squares_[square].points.size()) == capacity_) {
      split(square);
      draw(square, std::nullopt);
      square = squares_[square].children[quadrant(square, p)];
      draw(square, "active");
    }
    squares_[square].points.push_back(p);
    plane_.mark(p, "done");
    draw(square, std::nullopt);
  }

  // Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
  std::vector<int> search(const Box& box) {
    std::vector<int> found;
    looked_ = 0;
    search(0, box, found);
    return found;
  }

 private:
  int new_square(int x, int y, int size, int depth) {
    squares_.push_back(Square{x, y, size, depth, {}, {}});
    const int number = static_cast<int>(squares_.size()) - 1;
    draw(number, std::nullopt);
    return number;
  }

  void draw(int square, const std::optional<std::string>& state) {
    plane_.path("square " + std::to_string(square), squares_[square].corners(), true, state);
  }

  // Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
  int quadrant(int square, int p) const {
    const Square& s = squares_[square];
    const int half = s.size / 2;
    const int east = xs_[p] >= s.x + half ? 1 : 0;
    const int north = ys_[p] >= s.y + half ? 2 : 0;
    return east + north;
  }

  // Give a full square four children and hand its points down to them.
  void split(int square) {
    const int half = squares_[square].size / 2;
    t_.note("The square at (" + std::to_string(squares_[square].x) + ", " + std::to_string(squares_[square].y) +
            ") is full: split it into four of side " + std::to_string(half));
    for (int k = 0; k < 4; k++) {
      const int x = squares_[square].x + half * (k % 2);
      const int y = squares_[square].y + half * (k / 2);
      const int child = new_square(x, y, half, squares_[square].depth + 1);
      squares_[square].children.push_back(child);
    }
    for (int q : squares_[square].points) squares_[squares_[square].children[quadrant(square, q)]].points.push_back(q);
    squares_[square].points.clear();
    deepest_ = std::max(deepest_, squares_[square].depth + 1);
    t_.set("squares", static_cast<int>(squares_.size()));
    t_.set("depth", deepest_);
  }

  void search(int square, const Box& box, std::vector<int>& found) {
    const auto [x_lo, y_lo, x_hi, y_hi] = box;
    const Square& s = squares_[square];
    const bool overlaps = s.x <= x_hi && x_lo < s.x + s.size && s.y <= y_hi && y_lo < s.y + s.size;
    if (!overlaps) {
      // Nothing in this square can be in the rectangle: skip it and everything under it.
      draw(square, "rejected");
      std::vector<int> skipped;
      collect(square, skipped);
      if (!skipped.empty()) plane_.mark_all(skipped, "rejected");
      return;
    }
    draw(square, "active");
    for (int p : s.points) {
      looked_++;
      t_.set("points tested", looked_);
      if (x_lo <= xs_[p] && xs_[p] <= x_hi && y_lo <= ys_[p] && ys_[p] <= y_hi) {
        found.push_back(p);
        plane_.mark(p, "path");
        t_.set("found", static_cast<int>(found.size()));
      } else {
        plane_.mark(p, "visited");
      }
    }
    for (int child : s.children) search(child, box, found);
  }

  // The points in a square, untraced.
  void collect(int square, std::vector<int>& out) const {
    const Square& s = squares_[square];
    out.insert(out.end(), s.points.begin(), s.points.end());
    for (int child : s.children) collect(child, out);
  }

  Tracer& t_;
  TracedPlane& plane_;
  std::vector<int> xs_;
  std::vector<int> ys_;
  int capacity_;
  std::vector<Square> squares_;
  int deepest_ = 0;
  int looked_ = 0;
};

void run(const Json& input, Tracer& t) {
  const int size = static_cast<int>(input["size"].as_int());
  TracedPlane plane = t.plane("plane", Json(Json::Object{{"x_min", 0}, {"x_max", size}, {"y_min", 0}, {"y_max", size}}));
  std::vector<int> xs;
  std::vector<int> ys;
  for (const Json& point : input["points"].as_array()) {
    xs.push_back(static_cast<int>(point[0].as_int()));
    ys.push_back(static_cast<int>(point[1].as_int()));
  }
  const int capacity = static_cast<int>(input["capacity"].as_int());
  t.set("capacity", capacity);
  Quadtree tree(t, plane, xs, ys, size, capacity);
  std::vector<int> points;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const int p = plane.add(xs[i], ys[i], name(static_cast<int>(i)));
    points.push_back(p);
    tree.insert(p);
  }
  if (input.contains("range")) {
    const Box box = {static_cast<int>(input["range"][0].as_int()), static_cast<int>(input["range"][1].as_int()),
                     static_cast<int>(input["range"][2].as_int()), static_cast<int>(input["range"][3].as_int())};
    plane.mark_all(points, "idle");
    plane.path("range", {at(box[0], box[1]), at(box[2], box[1]), at(box[2], box[3]), at(box[0], box[3])}, true, "target");
    tree.search(box);
  }
}

ALGOVIZ_TOPIC("trees/quadtree", run)

}  // namespace
