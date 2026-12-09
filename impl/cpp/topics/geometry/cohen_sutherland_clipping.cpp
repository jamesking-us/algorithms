// Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//
// Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
// Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
// beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
// the segment crosses one of the lines it is beyond, and look at the codes again.
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int TOP = 8;
constexpr int BOTTOM = 4;
constexpr int RIGHT = 2;
constexpr int LEFT = 1;
constexpr int BITS[4] = {TOP, BOTTOM, RIGHT, LEFT};
const char* const EDGES[4] = {"top", "bottom", "right", "left"};

struct Window {
  double x_min, y_min, x_max, y_max;
};

using Positions = std::vector<std::pair<double, double>>;

// Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it.
int outcode(const Window& w, double x, double y) {
  int code = 0;
  if (y > w.y_max) {
    code |= TOP;
  } else if (y < w.y_min) {
    code |= BOTTOM;
  }
  if (x > w.x_max) {
    code |= RIGHT;
  } else if (x < w.x_min) {
    code |= LEFT;
  }
  return code;
}

// Write an outcode into its row of the table, one bit per column.
void show_code(TracedGrid& codes, int row, int code) {
  for (int c = 0; c < 4; c++) {
    codes.set(row, c, (code & BITS[c]) != 0 ? 1 : 0);
  }
}

// Clip segment k, between points p and q. Returns the part inside the window, or nothing if there is none.
std::optional<std::array<double, 4>> clip(TracedPlane& plane, TracedGrid& codes, Tracer& t, const Window& w, int p,
                                          int q, int k) {
  const std::string segment = "segment " + std::to_string(k);
  double x0 = plane.x(p);
  double y0 = plane.y(p);
  double x1 = plane.x(q);
  double y1 = plane.y(q);
  const double start_x0 = x0;
  const double start_y0 = y0;
  const double start_x1 = x1;
  const double start_y1 = y1;
  int code0 = outcode(w, x0, y0);
  show_code(codes, 0, code0);
  int code1 = outcode(w, x1, y1);
  show_code(codes, 1, code1);
  while (true) {
    if ((code0 | code1) == 0) {
      t.note("Both outcodes are 0000: the whole segment is inside. Keep it.");
      plane.path(segment, {{x0, y0}, {x1, y1}}, false, "done");
      plane.mark_all({p, q}, "done");
      return std::array<double, 4>{x0, y0, x1, y1};
    }
    if ((code0 & code1) != 0) {
      t.note("The outcodes share a bit: both ends are beyond the same line. Nothing is inside.");
      plane.path(segment, {{x0, y0}, {x1, y1}}, false, "rejected");
      plane.mark_all({p, q}, "rejected");
      return std::nullopt;
    }
    // At least one end is outside, and the segment may still cross the window: move that end
    // to where the segment crosses the first line its code says it is beyond.
    const int row = code0 != 0 ? 0 : 1;
    const int code = code0 != 0 ? code0 : code1;
    int column;
    double x;
    double y;
    Positions line;
    if (code & TOP) {
      column = 0;
      x = x0 + (x1 - x0) * (w.y_max - y0) / (y1 - y0);
      y = w.y_max;
      line = {{plane.x_min(), w.y_max}, {plane.x_max(), w.y_max}};
    } else if (code & BOTTOM) {
      column = 1;
      x = x0 + (x1 - x0) * (w.y_min - y0) / (y1 - y0);
      y = w.y_min;
      line = {{plane.x_min(), w.y_min}, {plane.x_max(), w.y_min}};
    } else if (code & RIGHT) {
      column = 2;
      x = w.x_max;
      y = y0 + (y1 - y0) * (w.x_max - x0) / (x1 - x0);
      line = {{w.x_max, plane.y_min()}, {w.x_max, plane.y_max()}};
    } else {
      column = 3;
      x = w.x_min;
      y = y0 + (y1 - y0) * (w.x_min - x0) / (x1 - x0);
      line = {{w.x_min, plane.y_min()}, {w.x_min, plane.y_max()}};
    }
    t.set("clip against", EDGES[column]);
    codes.mark(row, column, "pivot");
    plane.path("clip line", line, false, "pivot");
    // Everything from the original end to the crossing is outside: grey it out, then move the end.
    if (row == 0) {
      plane.path("piece cut off at P" + std::to_string(k), {{start_x0, start_y0}, {x, y}}, false, "rejected");
      plane.move(p, x, y);
      x0 = x;
      y0 = y;
      code0 = outcode(w, x0, y0);
    } else {
      plane.path("piece cut off at Q" + std::to_string(k), {{start_x1, start_y1}, {x, y}}, false, "rejected");
      plane.move(q, x, y);
      x1 = x;
      y1 = y;
      code1 = outcode(w, x1, y1);
    }
    plane.path(segment, {{x0, y0}, {x1, y1}}, false, "active");
    plane.path("clip line", {});
    codes.mark(row, column, "idle");
    show_code(codes, row, row == 0 ? code0 : code1);
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Window");
  t.legend("pivot", "Clip line");
  t.legend("active", "Being clipped");
  t.legend("done", "Kept");
  t.legend("rejected", "Cut off");
  TracedPlane plane = t.plane("plane", input["plane"]);
  const Json& bounds = input["window"];
  const Window w{bounds[0].as_double(), bounds[1].as_double(), bounds[2].as_double(), bounds[3].as_double()};
  plane.path("window", {{w.x_min, w.y_min}, {w.x_max, w.y_min}, {w.x_max, w.y_max}, {w.x_min, w.y_max}}, true,
             "target");
  TracedGrid codes = t.table("outcodes", {"P", "Q"}, {EDGES[0], EDGES[1], EDGES[2], EDGES[3]});
  int k = 0;
  for (const Json& segment : input["segments"].as_array()) {
    k++;
    const int p = plane.add(segment[0].as_double(), segment[1].as_double(), "P" + std::to_string(k));
    const int q = plane.add(segment[2].as_double(), segment[3].as_double(), "Q" + std::to_string(k));
    plane.path("segment " + std::to_string(k), {{plane.x(p), plane.y(p)}, {plane.x(q), plane.y(q)}}, false,
               "active");
    clip(plane, codes, t, w, p, q, k);
  }
}

ALGOVIZ_TOPIC("geometry/cohen-sutherland-clipping", run)

}  // namespace
