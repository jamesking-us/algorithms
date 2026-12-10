// Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//
// Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
// To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
// triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colour of each triangle in turn.
const char* const STATES[5] = {"frontier", "active", "tree", "pivot", "target"};

struct Vertex {
  double x, y, z;
};

// Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b.
double edge(double ax, double ay, double bx, double by, double px, double py) {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

// Rasterize one triangle into the buffers. Returns how many pixels it painted and how many were hidden.
std::pair<int, int> draw_triangle(TracedGrid& depth, TracedGrid& colour, Tracer& t, const std::string& name,
                                  const std::string& state, std::array<Vertex, 3> corners) {
  auto [x0, y0, z0] = corners[0];
  auto [x1, y1, z1] = corners[1];
  auto [x2, y2, z2] = corners[2];
  double area = edge(x0, y0, x1, y1, x2, y2);
  if (area < 0) {  // listed clockwise: swap two corners so that "inside" means left of every edge
    std::swap(x1, x2);
    std::swap(y1, y2);
    std::swap(z1, z2);
    area = -area;
  }
  if (area == 0) return {0, 0};  // seen edge-on: it covers no area
  const int rows = depth.rows();
  const int cols = depth.cols();
  const int left = std::max(static_cast<int>(std::min({x0, x1, x2})), 0);
  const int right = std::min(static_cast<int>(std::max({x0, x1, x2})), cols - 1);
  const int bottom = std::max(static_cast<int>(std::min({y0, y1, y2})), 0);
  const int top = std::min(static_cast<int>(std::max({y0, y1, y2})), rows - 1);

  int painted = 0;
  int hidden = 0;
  for (int py = top; py >= bottom; py--) {
    for (int px = left; px <= right; px++) {
      const double cx = px + 0.5;  // the pixel's centre
      const double cy = py + 0.5;
      const double w0 = edge(x1, y1, x2, y2, cx, cy);
      const double w1 = edge(x2, y2, x0, y0, cx, cy);
      const double w2 = edge(x0, y0, x1, y1, cx, cy);
      if (w0 < 0 || w1 < 0 || w2 < 0) continue;  // the centre is outside the triangle
      // The weights say how near the centre is to each corner; they blend the corners' depths.
      const double z = (w0 * z0 + w1 * z1 + w2 * z2) / area;
      const int r = rows - 1 - py;
      const double stored = depth.get_real(r, px);
      if (z < stored) {
        depth.set_real(r, px, z);
        colour.set_text(r, px, name);
        colour.mark(r, px, state);
        painted++;
      } else {
        hidden++;
      }
    }
  }
  t.set("painted", painted);
  t.set("hidden", hidden);
  return {painted, hidden};
}

void run(const Json& input, Tracer& t) {
  const int width = static_cast<int>(input["width"].as_int());
  const int height = static_cast<int>(input["height"].as_int());
  const double far = input["far"].as_double();
  std::vector<std::string> rows;
  for (int y = height - 1; y >= 0; y--) rows.push_back(std::to_string(y));
  std::vector<std::string> cols;
  for (int x = 0; x < width; x++) cols.push_back(std::to_string(x));
  TracedPlane scene =
      t.plane("scene", Json(Json::Object{{"x_min", 0}, {"x_max", width}, {"y_min", 0}, {"y_max", height}}));
  std::vector<std::array<Vertex, 3>> triangles;
  for (const Json& shape : input["triangles"].as_array()) {
    std::array<Vertex, 3> corners{};
    for (std::size_t k = 0; k < 3; k++) {
      corners[k] = {shape[k][0].as_double(), shape[k][1].as_double(), shape[k][2].as_double()};
    }
    triangles.push_back(corners);
  }
  for (std::size_t k = 0; k < triangles.size(); k++) {
    const std::string name(1, static_cast<char>('A' + k));
    const std::string state = STATES[k % 5];
    const std::array<Vertex, 3>& corners = triangles[k];
    t.legend(state, "Triangle " + name);
    scene.path(name, {{corners[0].x, corners[0].y}, {corners[1].x, corners[1].y}, {corners[2].x, corners[2].y}}, true,
               state);
    const int centre = scene.add((corners[0].x + corners[1].x + corners[2].x) / 3.0,
                                 (corners[0].y + corners[1].y + corners[2].y) / 3.0, name, "diamond");
    scene.mark(centre, state);
  }
  // Every pixel starts as far away as anything can be, with no colour.
  Json::Array values;
  for (int r = 0; r < height; r++) values.emplace_back(std::vector<double>(static_cast<std::size_t>(width), far));
  TracedGrid depth = t.grid("depth", Json(Json::Object{{"values", Json(std::move(values))}, {"row_labels", Json(rows)},
                                                      {"col_labels", Json(cols)}}));
  TracedGrid colour = t.table("colour", rows, cols);
  for (std::size_t k = 0; k < triangles.size(); k++) {
    const std::string name(1, static_cast<char>('A' + k));
    t.note("Draw triangle " + name);
    draw_triangle(depth, colour, t, name, STATES[k % 5], triangles[k]);
  }
}

ALGOVIZ_TOPIC("geometry/z-buffer", run)

}  // namespace
