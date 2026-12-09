// Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//
// Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
// part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
// line a new vertex is made at the crossing. The output of one pass is the input of the next.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double FAR = 100.0;  // how far to extend a window edge each way, to draw the whole line it lies on

using Positions = std::vector<std::pair<double, double>>;

// Positive when p is left of the directed line a -> b, negative when right, zero when on it.
double cross(double ax, double ay, double bx, double by, double px, double py) {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

// The polygon's vertices by name, for the variables panel.
std::string names(const std::vector<std::string>& labels, const std::vector<int>& polygon) {
  if (polygon.empty()) return "(empty)";
  std::string text;
  for (int p : polygon) {
    if (!text.empty()) text += " ";
    text += labels[static_cast<std::size_t>(p)];
  }
  return text;
}

Positions positions(const TracedPlane& plane, const std::vector<int>& polygon) {
  Positions out;
  for (int p : polygon) out.emplace_back(plane.x(p), plane.y(p));
  return out;
}

// Add point p to the end of this pass's output, and to the line drawn through it.
void keep(TracedPlane& plane, Tracer& t, const std::vector<std::string>& labels, std::vector<int>& output, int p) {
  output.push_back(p);
  if (output.size() == 1) {
    plane.path("output", {{plane.x(p), plane.y(p)}}, false, "tree");
  } else {
    plane.extend("output", plane.x(p), plane.y(p));
  }
  t.set("output", names(labels, output));
}

// Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.
// `labels` names every point so far; the first `corners` are the polygon's own corners and the
// rest are crossings, numbered from 1.
std::vector<int> clip_pass(TracedPlane& plane, Tracer& t, std::vector<std::string>& labels, int corners,
                           const std::vector<int>& polygon, double ax, double ay, double bx, double by) {
  std::vector<int> output;
  int s = polygon.back();
  for (int e : polygon) {
    plane.pair(s, e);
    const double s_side = cross(ax, ay, bx, by, plane.x(s), plane.y(s));
    const double e_side = cross(ax, ay, bx, by, plane.x(e), plane.y(e));
    if ((s_side >= 0) != (e_side >= 0)) {
      // The edge s -> e crosses the line: make a vertex where it does.
      const double x = plane.x(s) + (plane.x(e) - plane.x(s)) * s_side / (s_side - e_side);
      const double y = plane.y(s) + (plane.y(e) - plane.y(s)) * s_side / (s_side - e_side);
      labels.push_back(std::to_string(static_cast<int>(labels.size()) - corners + 1));
      const int crossing = plane.add(x, y, labels.back(), "diamond");
      keep(plane, t, labels, output, crossing);
    }
    if (e_side >= 0) {  // e is inside, or on the line: keep it
      plane.mark(e, "done");
      keep(plane, t, labels, output, e);
    } else {
      plane.mark(e, "rejected");
    }
    s = e;
  }
  return output;
}

// Clip the polygon against each edge of the convex window, given counter-clockwise. Returns what is left.
std::vector<int> sutherland_hodgman(TracedPlane& plane, Tracer& t, std::vector<std::string>& labels,
                                    std::vector<int> polygon, const Positions& window) {
  const int corners = static_cast<int>(labels.size());
  for (std::size_t i = 0; i < window.size(); i++) {
    const auto [ax, ay] = window[i];
    const auto [bx, by] = window[(i + 1) % window.size()];
    const std::pair<double, double> far_a{ax - FAR * (bx - ax), ay - FAR * (by - ay)};
    const std::pair<double, double> far_b{bx + FAR * (bx - ax), by + FAR * (by - ay)};
    plane.path("clip line", {far_a, far_b}, false, "pivot");
    t.set("input", names(labels, polygon));
    t.set("output", names(labels, {}));
    polygon = clip_pass(plane, t, labels, corners, polygon, ax, ay, bx, by);
    plane.path("output", {});
    if (polygon.empty()) {
      plane.path("polygon", {});
      t.note("Nothing is left: the polygon and the window do not overlap.");
      break;
    }
    plane.path("polygon", positions(plane, polygon), true, "active");
  }
  plane.path("clip line", {});
  if (!polygon.empty()) {
    plane.path("polygon", positions(plane, polygon), true, "done");
  }
  return polygon;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Window");
  t.legend("pivot", "Clip line");
  t.legend("active", "Polygon");
  t.legend("tree", "Output of this pass");
  t.legend("done", "Inside");
  t.legend("rejected", "Outside");
  TracedPlane plane = t.plane("plane", input["plane"]);
  Positions window;
  for (const Json& corner : input["window"].as_array()) {
    window.emplace_back(corner[0].as_double(), corner[1].as_double());
  }
  plane.path("window", window, true, "target");
  std::vector<std::string> labels;
  std::vector<int> polygon;
  for (const Json& corner : input["polygon"].as_array()) {
    labels.emplace_back(1, static_cast<char>('A' + labels.size()));
    polygon.push_back(plane.add(corner[0].as_double(), corner[1].as_double(), labels.back()));
  }
  plane.path("polygon", positions(plane, polygon), true, "active");
  sutherland_hodgman(plane, t, labels, polygon, window);
}

ALGOVIZ_TOPIC("geometry/sutherland-hodgman-clipping", run)

}  // namespace
