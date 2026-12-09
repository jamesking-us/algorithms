// Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//
// The tests that decide anything are exact: coordinates are whole numbers and the in-circle
// test is an integer determinant. Circumcentres are fractions, and are turned into floating
// point only to be drawn.
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A triangle far larger than the picture that holds every point (0..60): its corners lie
// far outside the plane, so the edges that reach them leave the picture.
constexpr std::array<std::array<std::int64_t, 2>, 3> kSuper = {{{-9973, -10007}, {10039, -9967}, {31, 10009}}};
constexpr int kSteps = 48;  // corners of the polygon drawn for a circle
constexpr double kTurn = 6.283185307179586 / kSteps;

using Triangle = std::array<int, 3>;
using Point = std::pair<double, double>;

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
std::int64_t in_circle(std::int64_t ax, std::int64_t ay, std::int64_t bx, std::int64_t by, std::int64_t cx,
                       std::int64_t cy, std::int64_t dx, std::int64_t dy) {
  const std::int64_t adx = ax - dx;
  const std::int64_t ady = ay - dy;
  const std::int64_t bdx = bx - dx;
  const std::int64_t bdy = by - dy;
  const std::int64_t cdx = cx - dx;
  const std::int64_t cdy = cy - dy;
  const std::int64_t ad = adx * adx + ady * ady;
  const std::int64_t bd = bdx * bdx + bdy * bdy;
  const std::int64_t cd = cdx * cdx + cdy * cdy;
  return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
}

// The centre of the circle through a, b and c: two exact fractions, one division each.
Point circumcentre(std::int64_t ax, std::int64_t ay, std::int64_t bx, std::int64_t by, std::int64_t cx,
                   std::int64_t cy) {
  const std::int64_t d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
  const std::int64_t a2 = ax * ax + ay * ay;
  const std::int64_t b2 = bx * bx + by * by;
  const std::int64_t c2 = cx * cx + cy * cy;
  const std::int64_t ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by);
  const std::int64_t uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax);
  return {static_cast<double>(ux) / static_cast<double>(d), static_cast<double>(uy) / static_cast<double>(d)};
}

// A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
std::vector<Point> circle(double cx, double cy, double px, double py) {
  const double dx = px - cx;
  const double dy = py - cy;
  std::vector<Point> corners;
  for (int k = 0; k < kSteps; k++) {
    const double c = fmath::cos(k * kTurn);
    const double s = fmath::sin(k * kTurn);
    corners.emplace_back(cx + (dx * c - dy * s), cy + (dx * s + dy * c));
  }
  return corners;
}

// Does the triangle have the directed edge u -> v?
bool has_edge(const Triangle& triangle, int u, int v) {
  for (std::size_t k = 0; k < 3; k++) {
    if (triangle[k] == u && triangle[(k + 1) % 3] == v) return true;
  }
  return false;
}

// Triangles are vertex numbers in counter-clockwise order. Vertices 0 .. n-1 are the points;
// n, n+1 and n+2 are the corners of the super-triangle.
class Delaunay {
 public:
  Delaunay(Tracer& t, TracedPlane& plane, std::vector<std::int64_t> xs, std::vector<std::int64_t> ys)
      : t_(t), plane_(plane), n_(static_cast<int>(xs.size())), xs_(std::move(xs)), ys_(std::move(ys)) {
    for (const auto& corner : kSuper) {
      xs_.push_back(corner[0]);
      ys_.push_back(corner[1]);
    }
  }

  void triangulate() {
    triangles_.push_back({n_, n_ + 1, n_ + 2});
    t_.note("Start with one huge triangle around every point; its corners are far outside the picture");
    for (int p = 0; p < n_; p++) insert(p);
    remove_super();
  }

  // Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that
  // share an edge; an edge on the hull gets a ray outwards instead.
  void voronoi() {
    t_.note("The Voronoi diagram: join the circumcentres of every two triangles that share an edge");
    std::vector<Point> centres;
    for (const Triangle& tri : triangles_) {
      const Point centre = circumcentre(X(tri[0]), Y(tri[0]), X(tri[1]), Y(tri[1]), X(tri[2]), Y(tri[2]));
      centres.push_back(centre);
      const auto [x, y] = centre;
      if (plane_.x_min() <= x && x <= plane_.x_max() && plane_.y_min() <= y && y <= plane_.y_max()) {
        plane_.add(x, y, std::nullopt, "diamond");
      }
    }
    int rays = 0;
    const int count = static_cast<int>(triangles_.size());
    for (int i = 0; i < count; i++) {
      const Triangle& triangle = triangles_[static_cast<std::size_t>(i)];
      for (std::size_t k = 0; k < 3; k++) {
        const int u = triangle[k];
        const int v = triangle[(k + 1) % 3];
        int neighbour = -1;
        for (int j = 0; j < count; j++) {
          if (has_edge(triangles_[static_cast<std::size_t>(j)], v, u)) neighbour = j;
        }
        const Point& from = centres[static_cast<std::size_t>(i)];
        if (neighbour > i) {
          plane_.path("voronoi " + std::to_string(i) + " " + std::to_string(neighbour),
                      {from, centres[static_cast<std::size_t>(neighbour)]}, false, "path");
        } else if (neighbour < 0) {
          // A hull edge: the cell boundary runs out to the right of u -> v, for ever.
          const double out_x = from.first + 100.0 * static_cast<double>(Y(v) - Y(u));
          const double out_y = from.second - 100.0 * static_cast<double>(X(v) - X(u));
          plane_.path("ray " + std::to_string(rays), {from, {out_x, out_y}}, false, "path");
          rays++;
        }
      }
    }
  }

 private:
  std::int64_t X(int v) const { return xs_[static_cast<std::size_t>(v)]; }
  std::int64_t Y(int v) const { return ys_[static_cast<std::size_t>(v)]; }
  bool is_super(int v) const { return v >= n_; }
  bool uses_super(const Triangle& tri) const { return is_super(tri[0]) || is_super(tri[1]) || is_super(tri[2]); }

  void draw_edge(int u, int v, const std::optional<std::string>& state) {
    const int a = std::min(u, v);
    const int b = std::max(u, v);
    if (is_super(a)) return;  // both ends are far outside the picture
    drawn_.insert({a, b});
    plane_.path("edge " + std::to_string(a) + " " + std::to_string(b),
                {{static_cast<double>(X(a)), static_cast<double>(Y(a))},
                 {static_cast<double>(X(b)), static_cast<double>(Y(b))}},
                false, state);
  }

  void erase_edge(int u, int v) {
    const int a = std::min(u, v);
    const int b = std::max(u, v);
    if (drawn_.erase({a, b}) > 0) plane_.path("edge " + std::to_string(a) + " " + std::to_string(b), {});
  }

  // Is point p strictly inside the circle through the triangle's corners?
  bool contains(const Triangle& tri, int p) const {
    return in_circle(X(tri[0]), Y(tri[0]), X(tri[1]), Y(tri[1]), X(tri[2]), Y(tri[2]), X(p), Y(p)) > 0;
  }

  // Remove every triangle whose circle holds p, then join p to the edge of the hole.
  void insert(int p) {
    for (const auto& [u, v] : fan_) draw_edge(u, v, std::nullopt);
    fan_.clear();
    plane_.mark(p, "active");

    std::vector<Triangle> bad;
    std::vector<Triangle> kept;
    for (const Triangle& triangle : triangles_) {
      tests_++;
      if (contains(triangle, p)) {
        bad.push_back(triangle);
      } else {
        kept.push_back(triangle);
      }
    }
    t_.set("in-circle tests", tests_);
    t_.set("cavity triangles", static_cast<int>(bad.size()));
    int circles = 0;
    for (const Triangle& tri : bad) {
      if (!uses_super(tri)) {
        const auto [centre_x, centre_y] =
            circumcentre(X(tri[0]), Y(tri[0]), X(tri[1]), Y(tri[1]), X(tri[2]), Y(tri[2]));
        plane_.path("circle " + std::to_string(circles),
                    circle(centre_x, centre_y, static_cast<double>(X(tri[0])), static_cast<double>(Y(tri[0]))), true,
                    "rejected");
        circles++;
      }
    }

    // The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
    // edge is inside the hole, and goes.
    std::vector<std::pair<int, int>> boundary;
    for (std::size_t i = 0; i < bad.size(); i++) {
      for (std::size_t k = 0; k < 3; k++) {
        const int u = bad[i][k];
        const int v = bad[i][(k + 1) % 3];
        bool shared = false;
        for (std::size_t j = 0; j < bad.size(); j++) {
          if (j != i && has_edge(bad[j], v, u)) shared = true;
        }
        if (!shared) {
          boundary.emplace_back(u, v);
        } else if (u < v) {
          erase_edge(u, v);
        }
      }
    }
    triangles_ = kept;
    for (const auto& [u, v] : boundary) {
      triangles_.push_back({u, v, p});
      draw_edge(p, u, "active");
      fan_.emplace_back(p, u);
    }
    for (int k = 0; k < circles; k++) plane_.path("circle " + std::to_string(k), {});
    plane_.mark(p, "visited");
    t_.set("triangles", static_cast<int>(triangles_.size()));
  }

  // Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation.
  void remove_super() {
    for (const auto& [u, v] : fan_) draw_edge(u, v, std::nullopt);
    fan_.clear();
    t_.note("Drop every triangle that uses a corner of the huge triangle");
    std::vector<Triangle> kept;
    for (const Triangle& triangle : triangles_) {
      if (uses_super(triangle)) {
        for (std::size_t k = 0; k < 3; k++) {
          const int u = triangle[k];
          const int v = triangle[(k + 1) % 3];
          if (is_super(u) || is_super(v)) erase_edge(u, v);  // an edge between two points stays: it is on the hull
        }
      } else {
        kept.push_back(triangle);
      }
    }
    triangles_ = kept;
    t_.set("triangles", static_cast<int>(triangles_.size()));
    std::vector<int> points;
    for (int i = 0; i < n_; i++) points.push_back(i);
    plane_.mark_all(points, "done");
  }

  Tracer& t_;
  TracedPlane& plane_;
  int n_;
  std::vector<std::int64_t> xs_;
  std::vector<std::int64_t> ys_;
  std::vector<Triangle> triangles_;
  std::set<std::pair<int, int>> drawn_;   // the edges on screen
  std::vector<std::pair<int, int>> fan_;  // the edges made by the last insertion
  int tests_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<std::int64_t> xs;
  std::vector<std::int64_t> ys;
  for (const Json& p : input["points"].as_array()) {
    xs.push_back(p[0].as_int());
    ys.push_back(p[1].as_int());
  }
  for (std::size_t i = 0; i < xs.size(); i++) {
    plane.add(static_cast<double>(xs[i]), static_cast<double>(ys[i]), name(static_cast<int>(i)));
  }
  Delaunay delaunay(t, plane, xs, ys);
  delaunay.triangulate();
  delaunay.voronoi();
}

ALGOVIZ_TOPIC("geometry/voronoi-and-delaunay", run)

}  // namespace
