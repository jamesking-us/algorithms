// Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//
// An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
// join the active edge list when their row comes and leave it after their top. Sorted by where
// they cross the row, the active edges pair up: the pixels between the first and second are
// inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
// from one row to the next, kept as an exact fraction in integers.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string LABELS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

// An edge crosses row y at x = num / dy, and num grows by dx from one row to the next.
struct Edge {
  int y_max;
  int num;
  int dy;
  int dx;
};

using Polygon = std::vector<std::vector<int>>;

// Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A.
std::string edge_name(int i, int n) {
  return std::string(1, LABELS[static_cast<std::size_t>(i)]) + LABELS[static_cast<std::size_t>((i + 1) % n)];
}

// The smallest integer at least a / b, for a >= 0 and b > 0.
int ceil_div(int a, int b) { return (a + b - 1) / b; }

// File every edge that is not horizontal under its lowest row.
std::vector<Edge> build_edge_table(TracedBuckets& table, const Polygon& polygon, int y_low) {
  std::vector<Edge> edges;
  const int n = static_cast<int>(polygon.size());
  for (int i = 0; i < n; i++) {
    int xa = polygon[static_cast<std::size_t>(i)][0];
    int ya = polygon[static_cast<std::size_t>(i)][1];
    int xb = polygon[static_cast<std::size_t>((i + 1) % n)][0];
    int yb = polygon[static_cast<std::size_t>((i + 1) % n)][1];
    if (ya > yb) {
      std::swap(xa, xb);
      std::swap(ya, yb);
    }
    edges.push_back({yb, xa * (yb - ya), yb - ya, xb - xa});
    if (ya != yb) {
      table.put(ya - y_low, i, edge_name(i, n));
    }
  }
  return edges;
}

// Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first.
bool comes_before(const std::vector<Edge>& edges, int a, int b) {
  const Edge& ea = edges[static_cast<std::size_t>(a)];
  const Edge& eb = edges[static_cast<std::size_t>(b)];
  const std::int64_t xa = static_cast<std::int64_t>(ea.num) * eb.dy;
  const std::int64_t xb = static_cast<std::int64_t>(eb.num) * ea.dy;
  if (xa != xb) return xa < xb;
  const std::int64_t sa = static_cast<std::int64_t>(ea.dx) * eb.dy;
  const std::int64_t sb = static_cast<std::int64_t>(eb.dx) * ea.dy;
  if (sa != sb) return sa < sb;
  return a < b;
}

// Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
// left or bottom edge. Returns the number of pixels filled.
int scanline_fill(TracedGrid& pixels, TracedBuckets& table, TracedGrid& active_edges, Tracer& t,
                  const Polygon& polygon) {
  const int n = static_cast<int>(polygon.size());
  int y_low = polygon[0][1];
  int y_high = polygon[0][1];
  for (const auto& corner : polygon) {
    y_low = std::min(y_low, corner[1]);
    y_high = std::max(y_high, corner[1]);
  }
  std::vector<Edge> edges = build_edge_table(table, polygon, y_low);
  std::vector<int> rows(static_cast<std::size_t>(n), -1);  // each edge's row in the active edges table
  int count = 0;
  for (int i = 0; i < n; i++) {
    if (edges[static_cast<std::size_t>(i)].dy != 0) rows[static_cast<std::size_t>(i)] = count++;
  }
  std::vector<int> active;
  int filled = 0;
  for (int y = y_low; y < y_high; y++) {
    t.set("y", y);
    // Edges whose lowest row this is join the active list.
    const int bucket = y - y_low;
    while (table.size(bucket) > 0) {
      const int i = table.peek_key(bucket, 0);
      table.remove(bucket, 0);
      active.push_back(i);
      const int row = rows[static_cast<std::size_t>(i)];
      const Edge& e = edges[static_cast<std::size_t>(i)];
      active_edges.set_real(row, 0, static_cast<double>(e.num) / e.dy);
      active_edges.set_real(row, 1, static_cast<double>(e.dx) / e.dy);
      active_edges.set(row, 2, e.y_max);
    }
    // Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
    for (std::size_t k = 1; k < active.size(); k++) {
      for (std::size_t j = k; j > 0 && comes_before(edges, active[j], active[j - 1]); j--) {
        std::swap(active[j], active[j - 1]);
      }
    }
    std::string order;
    for (int i : active) order += (order.empty() ? "" : " ") + edge_name(i, n);
    t.set("active edges", order);
    // Fill between the first and second crossing, the third and fourth, and so on.
    const int r = pixels.rows() - 1 - y;
    for (std::size_t k = 0; k + 1 < active.size(); k += 2) {
      const Edge& left = edges[static_cast<std::size_t>(active[k])];
      const Edge& right = edges[static_cast<std::size_t>(active[k + 1])];
      active_edges.mark(rows[static_cast<std::size_t>(active[k])], 0, "active");
      active_edges.mark(rows[static_cast<std::size_t>(active[k + 1])], 0, "active");
      for (int x = ceil_div(left.num, left.dy); x < ceil_div(right.num, right.dy); x++) {
        pixels.mark(r, x, "done");
        filled++;
      }
      active_edges.mark(rows[static_cast<std::size_t>(active[k])], 0, "idle");
      active_edges.mark(rows[static_cast<std::size_t>(active[k + 1])], 0, "idle");
    }
    // Edges whose top is the next row leave; the others step their crossing along.
    std::vector<int> still;
    for (int i : active) {
      const int row = rows[static_cast<std::size_t>(i)];
      Edge& e = edges[static_cast<std::size_t>(i)];
      if (e.y_max == y + 1) {
        active_edges.clear(row, 0);
        active_edges.clear(row, 1);
        active_edges.clear(row, 2);
        active_edges.mark(row, 0, "rejected");
      } else {
        e.num += e.dx;
        active_edges.set_real(row, 0, static_cast<double>(e.num) / e.dy);
        still.push_back(i);
      }
    }
    active = still;
  }
  t.set("filled", filled);
  return filled;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Corner");
  t.legend("done", "Filled");
  t.legend("active", "Span ends");
  t.legend("rejected", "Finished");
  const int width = static_cast<int>(input["width"].as_int());
  const int height = static_cast<int>(input["height"].as_int());
  Polygon polygon;
  for (const Json& corner : input["polygon"].as_array()) polygon.push_back(corner.as_int_vector());
  const int n = static_cast<int>(polygon.size());
  std::vector<std::string> row_labels;
  std::vector<std::string> col_labels;
  for (int y = height - 1; y >= 0; y--) row_labels.push_back(std::to_string(y));
  for (int x = 0; x < width; x++) col_labels.push_back(std::to_string(x));
  TracedGrid pixels = t.table("pixels", row_labels, col_labels);
  for (const auto& corner : polygon) {
    pixels.mark(height - 1 - corner[1], corner[0], "target");
  }
  int y_low = polygon[0][1];
  int y_high = polygon[0][1];
  for (const auto& corner : polygon) {
    y_low = std::min(y_low, corner[1]);
    y_high = std::max(y_high, corner[1]);
  }
  std::vector<std::string> scanlines;
  for (int y = y_low; y < y_high; y++) scanlines.push_back("y=" + std::to_string(y));
  TracedBuckets table = t.buckets("edge table", y_high - y_low, scanlines);
  std::vector<std::string> names;
  for (int i = 0; i < n; i++) {
    if (polygon[static_cast<std::size_t>(i)][1] != polygon[static_cast<std::size_t>((i + 1) % n)][1]) {
      names.push_back(edge_name(i, n));
    }
  }
  TracedGrid active_edges = t.table("active edges", names, {"x", "dx/dy", "y max"});
  scanline_fill(pixels, table, active_edges, t, polygon);
}

ALGOVIZ_TOPIC("geometry/scanline-fill", run)

}  // namespace
