// Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//
// Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
// point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
// cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
// between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
// exact-everywhere `fmath`, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Features = std::vector<std::pair<double, double>>;

// How far apart two points are that differ by (dx, dy).
double distance(const std::string& metric, double dx, double dy) {
  if (metric == "manhattan") return std::abs(dx) + std::abs(dy);
  const double squared = dx * dx + dy * dy;
  if (squared == 0.0) return 0.0;
  return fmath::exp(0.5 * fmath::log(squared));  // the square root, the same in every language
}

// The nearest and second-nearest features to (x, y) and their distances F1 and F2.
struct Nearest {
  int first = -1;
  int second = -1;
  double f1 = 0.0;
  double f2 = 0.0;
};

// Ties go to the feature listed first. With a single feature there is no second: it is -1 and F2 is F1.
Nearest two_nearest(const Features& features, const std::string& metric, double x, double y) {
  Nearest near;
  for (int k = 0; k < static_cast<int>(features.size()); k++) {
    const double d = distance(metric, x - features[k].first, y - features[k].second);
    if (near.first < 0 || d < near.f1) {
      near.second = near.first;
      near.f2 = near.f1;
      near.first = k;
      near.f1 = d;
    } else if (near.second < 0 || d < near.f2) {
      near.second = k;
      near.f2 = d;
    }
  }
  if (near.second < 0) near.f2 = near.f1;
  return near;
}

// F1 or F2 - F1 at (x, y).
double noise(const Features& features, const std::string& metric, const std::string& pattern, double x, double y) {
  const Nearest near = two_nearest(features, metric, x, y);
  return pattern == "F1" ? near.f1 : near.f2 - near.f1;
}

// Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining it to
// the features it measures from, then colour the whole plane with the noise.
void worley(TracedPlane& plane, TracedGrid& table, const Features& features, const std::string& metric,
            const std::string& pattern, int size) {
  const int probe = plane.add(0.5, 0.5, "sample", "diamond");
  for (int r = 0; r < size; r++) {
    const double y = size - r - 0.5;  // the table's top row is the top of the plane
    for (int c = 0; c < size; c++) {
      const double x = c + 0.5;
      plane.move(probe, x, y);
      const Nearest near = two_nearest(features, metric, x, y);
      plane.pair(probe, near.first);
      if (pattern == "F1") {
        table.set_real(r, c, near.f1);
      } else {
        if (near.second >= 0) {
          plane.pair(probe, near.second);
        }
        table.set_real(r, c, near.f2 - near.f1);
      }
    }
  }
  plane.remove(probe);
  plane.set_field(4 * size + 1, 4 * size + 1,
                  [&](double x, double y) { return noise(features, metric, pattern, x, y); });
}

void run(const Json& input, Tracer& t) {
  const int size = static_cast<int>(input["size"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  TracedPlane plane =
      t.plane("noise", Json(Json::Object{{"x_min", 0}, {"x_max", size}, {"y_min", 0}, {"y_max", size}}));
  Features features;
  const int count = static_cast<int>(input["features"].as_int());
  for (int k = 0; k < count; k++) {
    const double x = size * prng.next_double();
    const double y = size * prng.next_double();
    features.emplace_back(x, y);
    plane.add(x, y, "f" + std::to_string(k));
  }
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int k = 0; k < size; k++) {
    rows.push_back(std::to_string(size - 1 - k) + ".5");
    cols.push_back(std::to_string(k) + ".5");
  }
  TracedGrid table = t.table("samples", rows, cols);
  const std::string& metric = input["metric"].as_string();
  const std::string& pattern = input["pattern"].as_string();
  t.set("pattern", pattern);
  t.set("metric", metric);
  worley(plane, table, features, metric, pattern, size);
}

ALGOVIZ_TOPIC("simulation/worley-noise", run)

}  // namespace
