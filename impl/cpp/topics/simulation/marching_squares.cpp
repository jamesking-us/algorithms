// Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//
// The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
// level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
// bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
// them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
// two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
// the inside corners join through the middle of the cell.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Edge { TOP, RIGHT, BOTTOM, LEFT };

using Values = std::vector<std::vector<int>>;
using Pieces = std::vector<std::pair<Edge, Edge>>;

// The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
// `segments` swaps them when the middle is inside.
const Pieces CASES[16] = {
    {}, {{LEFT, BOTTOM}}, {{BOTTOM, RIGHT}}, {{LEFT, RIGHT}},
    {{TOP, RIGHT}}, {{LEFT, BOTTOM}, {TOP, RIGHT}}, {{TOP, BOTTOM}}, {{LEFT, TOP}},
    {{LEFT, TOP}}, {{TOP, BOTTOM}}, {{LEFT, TOP}, {BOTTOM, RIGHT}}, {{TOP, RIGHT}},
    {{LEFT, RIGHT}}, {{BOTTOM, RIGHT}}, {{LEFT, BOTTOM}}, {},
};

// The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1.
int case_number(const Values& values, int r, int c, double level) {
  int number = 0;
  if (values[r][c] >= level) number += 8;
  if (values[r][c + 1] >= level) number += 4;
  if (values[r + 1][c + 1] >= level) number += 2;
  if (values[r + 1][c] >= level) number += 1;
  return number;
}

// The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners, which
// cuts off the two outside corners instead.
const Pieces& segments(const Values& values, int r, int c, int number, double level) {
  if (number == 5 || number == 10) {
    const int middle = values[r][c] + values[r][c + 1] + values[r + 1][c + 1] + values[r + 1][c];
    if (middle >= 4.0 * level) return CASES[15 - number];
  }
  return CASES[number];
}

// Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j) of
// the grid is at x = j, y = rows - i, so the picture is the right way up.
std::pair<double, double> crossing(const Values& values, int rows, int r, int c, Edge edge, double level) {
  int r1 = r, c1 = c, r2 = r + 1, c2 = c;  // the left edge
  if (edge == TOP) {
    r2 = r;
    c2 = c + 1;
  } else if (edge == RIGHT) {
    c1 = c + 1;
    c2 = c + 1;
  } else if (edge == BOTTOM) {
    r1 = r + 1;
    c2 = c + 1;
  }
  const int a = values[r1][c1];
  const int b = values[r2][c2];
  const double t = (level - a) / (b - a);
  return {c1 + t * (c2 - c1), (rows - r1) + t * ((rows - r2) - (rows - r1))};
}

// Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces.
int marching_squares(TracedPlane& plane, TracedGrid& cases, Tracer& t, const Values& values, double level) {
  const int rows = static_cast<int>(values.size()) - 1;
  const int cols = static_cast<int>(values[0].size()) - 1;
  int pieces = 0;
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      plane.path("cell", {{c, rows - r}, {c + 1, rows - r}, {c + 1, rows - r - 1}, {c, rows - r - 1}}, true,
                 "active");
      const int number = case_number(values, r, c, level);
      cases.set(r, c, number);
      for (const auto& [edge1, edge2] : segments(values, r, c, number, level)) {
        pieces++;
        plane.path("piece " + std::to_string(pieces),
                   {crossing(values, rows, r, c, edge1, level), crossing(values, rows, r, c, edge2, level)}, false,
                   "path");
      }
    }
  }
  plane.path("cell", {});
  t.set("pieces", pieces);
  return pieces;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Inside (at or above the level)");
  t.legend("active", "Cell being cased");
  t.legend("path", "Contour");
  Values values;
  for (const Json& row : input["values"].as_array()) values.push_back(row.as_int_vector());
  const double level = input["level"].as_double();
  const int rows = static_cast<int>(values.size()) - 1;
  const int cols = static_cast<int>(values[0].size()) - 1;
  TracedPlane plane = t.plane("field", Json(Json::Object{{"x_min", 0}, {"x_max", cols}, {"y_min", 0}, {"y_max", rows}}));
  plane.set_field(cols + 1, rows + 1, [&](double x, double y) {
    return static_cast<double>(values[rows - static_cast<int>(y)][static_cast<int>(x)]);
  });
  std::vector<int> inside;
  for (int i = 0; i <= rows; i++) {
    for (int j = 0; j <= cols; j++) {
      const int point = plane.add(j, rows - i, std::to_string(values[i][j]));
      if (values[i][j] >= level) inside.push_back(point);
    }
  }
  plane.mark_all(inside, "done");
  Json::Array lines;
  for (int r = 0; r < rows; r++) lines.emplace_back(std::string(static_cast<std::size_t>(cols), '.'));
  TracedGrid cases = t.grid("cases", Json(Json::Object{{"cells", Json(std::move(lines))}}));
  t.set("level", level);
  marching_squares(plane, cases, t, values, level);
}

ALGOVIZ_TOPIC("simulation/marching-squares", run)

}  // namespace
