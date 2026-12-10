// Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//
// Fisher's idea: project the points onto a line so that the two class means land far apart while each class
// stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
// adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
// the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
// for comparison: it follows the spread of all the points, which need not separate them at all.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const NAMES[] = {"A", "B"};

struct Vector {
  double x;
  double y;
};

// The symmetric scatter matrix [[xx, xy], [xy, yy]], as its three different entries.
struct Scatter {
  double xx;
  double xy;
  double yy;
};

// The mean of the points of class k.
Vector class_mean(const TracedPlane& plane, const std::vector<int>& points, const std::vector<int>& labels, int k) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  int count = 0;
  for (std::size_t i = 0; i < points.size(); i++) {
    if (labels[i] == k) {
      sum_x += plane.x(points[i]);
      sum_y += plane.y(points[i]);
      count++;
    }
  }
  return {sum_x / count, sum_y / count};
}

// S_w: for every point, the outer product of its offset from its own class mean, summed.
Scatter within_scatter(const TracedPlane& plane, TracedGrid& scatter, const std::vector<int>& points,
                       const std::vector<int>& labels, const std::vector<Vector>& means) {
  double xx = 0.0;
  double xy = 0.0;
  double yy = 0.0;
  for (std::size_t i = 0; i < points.size(); i++) {
    const Vector& mean = means[static_cast<std::size_t>(labels[i])];
    const double dx = plane.x(points[i]) - mean.x;
    const double dy = plane.y(points[i]) - mean.y;
    xx += dx * dx;
    xy += dx * dy;
    yy += dy * dy;
  }
  scatter.set_real(0, 0, xx);
  scatter.set_real(0, 1, xy);
  scatter.set_real(1, 0, xy);
  scatter.set_real(1, 1, yy);
  return {xx, xy, yy};
}

// w = S_w^-1 d for the difference d of the means, scaled to length 1.
//
// The inverse of [[a, b], [b, c]] is [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every
// class lies on a line), the difference of the means itself is used.
Vector fisher_direction(const Scatter& s, double dx, double dy) {
  const double det = s.xx * s.yy - s.xy * s.xy;
  double wx = dx;
  double wy = dy;
  if (det > 0.0) {
    wx = (s.yy * dx - s.xy * dy) / det;
    wy = (s.xx * dy - s.xy * dx) / det;
  }
  const double length = std::sqrt(wx * wx + wy * wy);
  if (length == 0.0) return {1.0, 0.0};
  return {wx / length, wy / length};
}

// The direction of greatest spread of all the points together, ignoring the classes.
//
// For the covariance [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with
// m = (a + c) / 2, and (b, lambda - a) or (lambda - c, b) points along it.
Vector principal_direction(const TracedPlane& plane, const std::vector<int>& points) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  for (int p : points) {
    sum_x += plane.x(p);
    sum_y += plane.y(p);
  }
  const double mean_x = sum_x / static_cast<double>(points.size());
  const double mean_y = sum_y / static_cast<double>(points.size());
  double a = 0.0;
  double b = 0.0;
  double c = 0.0;
  for (int p : points) {
    const double dx = plane.x(p) - mean_x;
    const double dy = plane.y(p) - mean_y;
    a += dx * dx;
    b += dx * dy;
    c += dy * dy;
  }
  const double half = (a - c) / 2.0;
  const double largest = (a + c) / 2.0 + std::sqrt(half * half + b * b);
  Vector v = a >= c ? Vector{largest - c, b} : Vector{b, largest - a};
  const double length = std::sqrt(v.x * v.x + v.y * v.y);
  if (length == 0.0) return {1.0, 0.0};
  return {v.x / length, v.y / length};
}

// Two ends of the line through c along v, far enough apart to cross the whole plane.
std::vector<std::pair<double, double>> line_along(const TracedPlane& plane, const Vector& c, const Vector& v) {
  const double reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min());
  return {{c.x - reach * v.x, c.y - reach * v.y}, {c.x + reach * v.x, c.y + reach * v.y}};
}

// Put each point in class B when its projection lies past the midpoint of the projected means.
// Returns the points that land in the wrong class.
std::vector<int> misclassified(const TracedPlane& plane, const std::vector<int>& points, const std::vector<int>& labels,
                               const std::vector<Vector>& means, const Vector& v) {
  const double threshold = ((means[0].x + means[1].x) / 2.0) * v.x + ((means[0].y + means[1].y) / 2.0) * v.y;
  const bool b_high = (means[1].x - means[0].x) * v.x + (means[1].y - means[0].y) * v.y >= 0.0;  // which side is B?
  std::vector<int> wrong;
  for (std::size_t i = 0; i < points.size(); i++) {
    const double along = plane.x(points[i]) * v.x + plane.y(points[i]) * v.y;
    const int guess = (along > threshold) == b_high ? 1 : 0;
    if (guess != labels[i]) wrong.push_back(points[i]);
  }
  return wrong;
}

// Move every point to the nearest point of the line through c along v: one number instead of two.
void project(TracedPlane& plane, const std::vector<int>& points, const Vector& c, const Vector& v) {
  for (int p : points) {
    const double along = (plane.x(p) - c.x) * v.x + (plane.y(p) - c.y) * v.y;
    plane.move(p, c.x + along * v.x, c.y + along * v.y);
  }
}

// Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it.
Vector lda(TracedPlane& plane, TracedGrid& scatter, Tracer& t, const std::vector<int>& points,
           const std::vector<int>& labels) {
  const std::vector<Vector> means = {class_mean(plane, points, labels, 0), class_mean(plane, points, labels, 1)};
  for (int k = 0; k < 2; k++) {
    const std::size_t index = static_cast<std::size_t>(k);
    const int centre = plane.add(means[index].x, means[index].y, std::string("mean ") + NAMES[k], "diamond");
    plane.group(centre, k);
  }
  const Scatter s = within_scatter(plane, scatter, points, labels, means);

  const Vector w = fisher_direction(s, means[1].x - means[0].x, means[1].y - means[0].y);
  const Vector mid{(means[0].x + means[1].x) / 2.0, (means[0].y + means[1].y) / 2.0};
  plane.path("LDA direction", line_along(plane, mid, w), false, "path");
  t.set("threshold", mid.x * w.x + mid.y * w.y);
  // The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
  plane.path("boundary", line_along(plane, mid, Vector{-w.y, w.x}), false, "done");
  const std::vector<int> wrong = misclassified(plane, points, labels, means, w);
  if (!wrong.empty()) plane.mark_all(wrong, "rejected");
  t.set("errors along LDA", static_cast<int>(wrong.size()));

  const Vector p = principal_direction(plane, points);
  plane.path("PCA direction", line_along(plane, mid, p), false, "visited");
  t.set("errors along PCA", static_cast<int>(misclassified(plane, points, labels, means, p).size()));

  project(plane, points, mid, w);
  return w;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "LDA direction");
  t.legend("done", "Boundary");
  t.legend("visited", "PCA direction");
  t.legend("rejected", "Misclassified");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<int> labels;
  for (int k = 0; k < 2; k++) {
    for (const Json& item : input["classes"][static_cast<std::size_t>(k)].as_array()) {
      const int p = plane.add(item[0].as_double(), item[1].as_double());
      plane.group(p, k);
      points.push_back(p);
      labels.push_back(k);
    }
  }
  TracedGrid scatter = t.table("within-class scatter", {"x", "y"}, {"x", "y"});
  lda(plane, scatter, t, points, labels);
}

ALGOVIZ_TOPIC("machine-learning/linear-discriminant-analysis", run)

}  // namespace
