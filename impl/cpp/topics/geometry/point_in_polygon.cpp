// Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Corner = std::pair<double, double>;

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Is the point inside the polygon? `polygon` lists the corners in order; the last joins the first.
// A point exactly on the boundary may be reported either way.
bool inside(TracedPlane& plane, Tracer& t, const std::vector<Corner>& polygon, int point) {
  const double x = plane.x(point);
  const double y = plane.y(point);
  plane.path("ray", {{x, y}, {plane.x_max(), y}}, false, "active");
  int crossings = 0;
  std::vector<int> marks;
  t.set("crossings", crossings);
  for (std::size_t i = 0; i < polygon.size(); i++) {
    const auto [ax, ay] = polygon[i];
    const auto [bx, by] = polygon[(i + 1) % polygon.size()];
    plane.path("edge", {{ax, ay}, {bx, by}}, false, "frontier");
    // The half-open rule: an end exactly level with the point counts as below it. An edge then
    // meets the ray's line only if exactly one of its ends is above, and a level edge never does.
    if ((ay > y) != (by > y)) {
      // Where the edge is level with the point. It is a crossing if that is to the right.
      const double level_x = ax + (y - ay) * (bx - ax) / (by - ay);
      if (level_x > x) {
        crossings++;
        marks.push_back(plane.add(level_x, y, std::nullopt, "diamond"));
        t.set("crossings", crossings);
      }
    }
  }
  // Each crossing passes from inside to outside or back, and far to the right is outside.
  const bool odd = crossings % 2 == 1;
  plane.mark(point, odd ? "done" : "rejected");
  if (!marks.empty()) plane.remove_all(marks);
  return odd;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<Corner> polygon;
  for (const Json& corner : input["polygon"].as_array()) {
    polygon.emplace_back(corner[0].as_double(), corner[1].as_double());
  }
  plane.path("polygon", polygon, true);
  int count = 0;
  for (const Json& query : input["queries"].as_array()) {
    const int point = plane.add(query[0].as_double(), query[1].as_double(), name(count));
    inside(plane, t, polygon, point);
    count++;
  }
  plane.path("edge", {});
  plane.path("ray", {});
}

ALGOVIZ_TOPIC("geometry/point-in-polygon", run);

}  // namespace
