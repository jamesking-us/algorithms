// The shoelace formula: the signed area of a polygon from the cross products of its corners.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
// Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
// adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
std::int64_t shoelace(TracedPlane& plane, Tracer& t, TracedGrid& table, const std::vector<int>& xs,
                      const std::vector<int>& ys) {
  const int n = static_cast<int>(xs.size());
  std::int64_t total = 0;
  for (int i = 0; i < n; i++) {
    const int j = (i + 1) % n;
    plane.pair(i, j);
    const int down = xs[i] * ys[j];  // one lace of the shoe: x times the next y
    const int up = xs[j] * ys[i];    // the other lace: the next x times y
    const int term = down - up;
    total += term;
    // The triangle from the origin to this edge counts with a plus when the edge goes
    // counter-clockwise around the origin, and with a minus when it goes clockwise.
    const std::vector<std::pair<double, double>> triangle{{0, 0}, {xs[i], ys[i]}, {xs[j], ys[j]}};
    plane.path("triangle", triangle, true, term >= 0 ? "done" : "rejected");
    table.set(i, 2, down);
    table.set(i, 3, up);
    table.set(i, 4, term);
    table.set(i, 5, static_cast<int>(total));
    t.set("twice the area", total);
  }
  plane.path("triangle", {});
  return total;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Adds area");
  t.legend("rejected", "Takes area away");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> xs;
  std::vector<int> ys;
  for (const Json& corner : input["polygon"].as_array()) {
    xs.push_back(static_cast<int>(corner[0].as_int()));
    ys.push_back(static_cast<int>(corner[1].as_int()));
  }
  std::vector<std::string> names;
  for (std::size_t i = 0; i < xs.size(); i++) names.push_back(name(static_cast<int>(i)));
  for (std::size_t i = 0; i < xs.size(); i++) plane.add(xs[i], ys[i], names[i]);
  plane.add(0, 0, std::string("O"), "diamond");
  std::vector<std::pair<double, double>> outline;
  for (std::size_t i = 0; i < xs.size(); i++) outline.emplace_back(xs[i], ys[i]);
  plane.path("polygon", outline, true);
  TracedGrid table = t.table("terms", names, {"x", "y", "x × next y", "next x × y", "term", "sum"});
  for (int i = 0; i < static_cast<int>(xs.size()); i++) {
    table.set(i, 0, xs[static_cast<std::size_t>(i)]);
    table.set(i, 1, ys[static_cast<std::size_t>(i)]);
  }
  const std::int64_t total = shoelace(plane, t, table, xs, ys);
  // Half the sum is the area, and its sign says which way round the corners go.
  t.set("area", static_cast<double>(std::llabs(total)) / 2);
  t.set("orientation", total > 0 ? "counter-clockwise" : total < 0 ? "clockwise" : "none: no area");
}

ALGOVIZ_TOPIC("geometry/shoelace-area", run);

}  // namespace
