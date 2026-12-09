// Principal component analysis: find the direction along which the data varies most, and measure every point along it.
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The covariance matrix [[xx, xy], [xy, yy]], as its three different entries.
struct Covariance {
  double xx;
  double xy;
  double yy;
};

struct Vector {
  double x;
  double y;
};

// Move the data so that its mean sits at the origin: PCA is about spread, not position.
void centre(TracedPlane& plane, const std::vector<int>& points) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  for (int p : points) {
    sum_x += plane.x(p);
    sum_y += plane.y(p);
  }
  const double mean_x = sum_x / static_cast<double>(points.size());
  const double mean_y = sum_y / static_cast<double>(points.size());
  const int mean = plane.add(mean_x, mean_y, "mean", "diamond");
  for (int p : points) plane.move(p, plane.x(p) - mean_x, plane.y(p) - mean_y);
  plane.move(mean, 0.0, 0.0);
}

// The covariance matrix of centred data.
Covariance covariance(const TracedPlane& plane, const std::vector<int>& points) {
  double xx = 0.0;
  double xy = 0.0;
  double yy = 0.0;
  for (int p : points) {
    xx += plane.x(p) * plane.x(p);
    xy += plane.x(p) * plane.y(p);
    yy += plane.y(p) * plane.y(p);
  }
  const double divisor = static_cast<double>(std::max<std::size_t>(points.size(), 2) - 1);
  return {xx / divisor, xy / divisor, yy / divisor};
}

// The variance of the data measured along the unit vector v: v · (C v).
double variance_along(const Covariance& c, const Vector& v) {
  return v.x * (c.xx * v.x + c.xy * v.y) + v.y * (c.xy * v.x + c.yy * v.y);
}

// Two ends of the line through the origin along v, far enough apart to cross the whole plane.
std::vector<std::pair<double, double>> line_through_origin(const TracedPlane& plane, const Vector& v) {
  const double reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min());
  return {{-reach * v.x, -reach * v.y}, {reach * v.x, reach * v.y}};
}

// Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.
//
// Each multiplication stretches the vector most along the direction of greatest variance, so
// that direction takes over. Returns the unit vector it settles on.
Vector first_component(TracedPlane& plane, Tracer& t, const Covariance& c, Vector start, int max_iterations,
                       double tolerance) {
  double length = std::sqrt(start.x * start.x + start.y * start.y);
  Vector v{start.x / length, start.y / length};
  plane.path("direction", line_through_origin(plane, v));
  t.set("variance along it", variance_along(c, v));
  for (int iteration = 1; iteration <= max_iterations; iteration++) {
    Vector w{c.xx * v.x + c.xy * v.y, c.xy * v.x + c.yy * v.y};
    length = std::sqrt(w.x * w.x + w.y * w.y);
    if (length == 0.0) break;  // no variance in this direction at all: nothing to follow
    w.x /= length;
    w.y /= length;
    const double turned = (w.x - v.x) * (w.x - v.x) + (w.y - v.y) * (w.y - v.y);
    v = w;
    t.set("iteration", iteration);
    plane.path("direction", line_through_origin(plane, v));
    t.set("variance along it", variance_along(c, v));
    if (turned < tolerance * tolerance) break;
  }
  return v;
}

// Replace each point by the nearest point of the line: one coordinate along v instead of two.
std::vector<double> project(TracedPlane& plane, const std::vector<int>& points, const Vector& v) {
  std::vector<double> scores;
  for (int p : points) {
    const double along = plane.x(p) * v.x + plane.y(p) * v.y;
    plane.move(p, along * v.x, along * v.y);
    scores.push_back(along);
  }
  return scores;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  for (const Json& item : input["points"].as_array()) {
    points.push_back(plane.add(item[0].as_double(), item[1].as_double()));
  }
  centre(plane, points);
  const Covariance c = covariance(plane, points);
  t.set("variance of x", c.xx);
  t.set("variance of y", c.yy);
  t.set("covariance", c.xy);
  const Vector start{input["start"][0].as_double(), input["start"][1].as_double()};
  const int max_iterations = static_cast<int>(input["max_iterations"].as_int());
  const Vector v = first_component(plane, t, c, start, max_iterations, input["tolerance"].as_double());
  project(plane, points, v);
  if (c.xx + c.yy > 0.0) t.set("share of variance kept", variance_along(c, v) / (c.xx + c.yy));
}

ALGOVIZ_TOPIC("machine-learning/principal-component-analysis", run)

}  // namespace
