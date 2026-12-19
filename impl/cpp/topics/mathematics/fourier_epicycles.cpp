// Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//
// Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
// the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
// starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
// of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
// only the largest few gives the closest outline that so few circles can draw.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kTau = 6.283185307179586;
constexpr int kRows = 8;  // how many of the largest circles the table lists
enum Column { kTurns, kRadius };  // its columns

using Points = std::vector<std::pair<double, double>>;

// The square root by Newton's iteration, written out so that all four languages get the same digits.
//
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
// sizes met here. In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// A number that is not negative, to two decimal places.
std::string two_places(double value) {
  const int hundredths = static_cast<int>(value * 100.0 + 0.5);
  return std::to_string(hundredths / 100) + "." + std::to_string(hundredths / 10 % 10) + std::to_string(hundredths % 10);
}

// The transform of an outline, and the circles it stands for, largest first.
class Epicycles {
 public:
  Epicycles(std::vector<double> xs, std::vector<double> ys)
      : xs_(std::move(xs)), ys_(std::move(ys)), n_(static_cast<int>(xs_.size())) {
    transform();
    // The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
    for (int k = 1; k < n_; k++) order_.push_back(k);
    std::stable_sort(order_.begin(), order_.end(), [this](int a, int b) {
      const double size_a = size2(a);
      const double size_b = size2(b);
      if (size_a != size_b) return size_a > size_b;
      return a < b;
    });
  }

  const std::vector<double>& xs() const { return xs_; }
  const std::vector<double>& ys() const { return ys_; }
  int order(int i) const { return order_[static_cast<std::size_t>(i)]; }

  // The squared radius of circle k.
  double size2(int k) const {
    const std::size_t at = static_cast<std::size_t>(k);
    return re_[at] * re_[at] + im_[at] * im_[at];
  }

  // How often circle k turns per trip round the outline: the upper half of the k turn backwards.
  int turns(int k) const { return k <= n_ / 2 ? k : k - n_; }

  // The joints of the chain of the largest `circles` circles, `step` of `steps` of the way round:
  // the centre, then the end of each radius in turn. The last joint is the pen.
  Points chain(int circles, int step, int steps) const {
    double x = re_[0];
    double y = im_[0];
    Points joints = {{x, y}};
    const int count = std::min(circles, static_cast<int>(order_.size()));
    for (int i = 0; i < count; i++) {
      const int k = order_[static_cast<std::size_t>(i)];
      const std::size_t at = static_cast<std::size_t>(k);
      const int turning = turns(k);
      const int forward = turning >= 0 ? turning : -turning;
      const double angle = kTau * (forward * step % steps) / steps;
      const double c = fmath::cos(angle);
      const double sine = fmath::sin(angle);
      const double s = turning >= 0 ? sine : -sine;
      x += re_[at] * c - im_[at] * s;  // (re + i im)(c + is)
      y += re_[at] * s + im_[at] * c;
      joints.emplace_back(x, y);
    }
    return joints;
  }

  // The root-mean-square distance from the outline's points to where the pen is at their moments.
  double error(int circles) const {
    double total = 0.0;
    for (int j = 0; j < n_; j++) {
      const std::pair<double, double> pen = chain(circles, j, n_).back();
      const std::size_t at = static_cast<std::size_t>(j);
      total += (pen.first - xs_[at]) * (pen.first - xs_[at]) + (pen.second - ys_[at]) * (pen.second - ys_[at]);
    }
    return square_root(total / n_);
  }

 private:
  // c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k.
  void transform() {
    const int n = n_;
    for (int k = 0; k < n; k++) {
      double sum_re = 0.0;
      double sum_im = 0.0;
      for (int j = 0; j < n; j++) {
        const std::size_t at = static_cast<std::size_t>(j);
        const double angle = kTau * (k * j % n) / n;
        const double c = fmath::cos(angle);
        const double s = fmath::sin(angle);
        sum_re += xs_[at] * c + ys_[at] * s;  // (x + iy)(c - is)
        sum_im += ys_[at] * c - xs_[at] * s;
      }
      re_.push_back(sum_re / n);
      im_.push_back(sum_im / n);
    }
  }

  std::vector<double> xs_;
  std::vector<double> ys_;
  int n_;
  std::vector<double> re_;
  std::vector<double> im_;
  std::vector<int> order_;
};

// How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside.
double outside(const std::vector<double>& xs, const std::vector<double>& ys, double x, double y) {
  const double gaps[4] = {*std::min_element(xs.begin(), xs.end()) - x, x - *std::max_element(xs.begin(), xs.end()),
                          *std::min_element(ys.begin(), ys.end()) - y, y - *std::max_element(ys.begin(), ys.end())};
  double over = 0.0;
  for (double gap : gaps) {
    if (gap > over) over = gap;
  }
  return over;
}

// Turn the chain once, drawing it every few steps and the pen's path at every step.
// Returns how far the pen strays outside the outline's box.
double draw(const Epicycles& epicycles, int circles, int steps, int arm_every, TracedPlane& plane) {
  plane.path("pen", {}, false, "path");
  double strayed = 0.0;
  for (int step = 0; step <= steps; step++) {
    const Points joints = epicycles.chain(circles, step % steps, steps);
    if (step % arm_every == 0) {
      plane.path("chain", joints, false, "active");
    }
    const double x = joints.back().first;
    const double y = joints.back().second;
    plane.extend("pen", x, y);
    const double over = outside(epicycles.xs(), epicycles.ys(), x, y);
    if (over > strayed) strayed = over;
  }
  return strayed;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Chain of radii");
  t.legend("path", "Path of the pen");
  t.legend("done", "Circle in use");
  std::vector<double> xs;
  std::vector<double> ys;
  Points outline;
  for (const Json& p : input["points"].as_array()) {
    xs.push_back(p[0].as_double());
    ys.push_back(p[1].as_double());
    outline.emplace_back(xs.back(), ys.back());
  }
  TracedPlane plane = t.plane("drawing", input["plane"]);
  plane.path("outline", outline, true);
  const Epicycles epicycles(xs, ys);
  const int count = static_cast<int>(xs.size());
  const int rows = std::min(kRows, count - 1);
  std::vector<std::string> names;
  for (int i = 0; i < rows; i++) names.push_back(std::to_string(i + 1));
  TracedGrid table = t.table("circles", names, {"turns", "radius"});
  TracedPlot chart = t.plot("error", {"rms error"}, "circles", "distance");
  t.set("points", count);
  for (int i = 0; i < rows; i++) {
    const int k = epicycles.order(i);
    table.set(i, kTurns, epicycles.turns(k));
    const double radius = square_root(epicycles.size2(k));
    table.set_real(i, kRadius, static_cast<int>(radius * 100.0 + 0.5) / 100.0);  // to two places
  }
  chart.add("rms error", 0, epicycles.error(0));
  const int steps = static_cast<int>(input["steps"].as_int());
  const int arm_every = static_cast<int>(input["arm_every"].as_int());
  int used = 0;
  for (const Json& item : input["circles"].as_array()) {
    const int circles = static_cast<int>(item.as_int());
    t.set("circles", circles);
    for (int i = used; i < std::min(circles, rows); i++) {
      table.mark(i, kTurns, "done");
    }
    for (int i = std::min(circles, rows); i < used; i++) {
      table.mark(i, kTurns, "idle");
    }
    used = std::min(circles, rows);
    const double strayed = draw(epicycles, circles, steps, arm_every, plane);
    chart.add("rms error", circles, epicycles.error(circles));
    t.set("furthest outside the outline's box", two_places(strayed));
  }
}

ALGOVIZ_TOPIC("mathematics/fourier-epicycles", run)

}  // namespace
