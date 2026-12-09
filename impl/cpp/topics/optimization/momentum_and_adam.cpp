// Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A surface. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴.
// Positive a and b make a bowl. A negative b with a positive q makes a saddle:
// a ridge along dy = 0 with a trough on either side of it.
struct Surface {
  double cx, cy, a, b, q;
};

// The trail of each method is drawn in the colour its line has on the chart.
const std::vector<std::string> trail_colours{"tree", "active", "done"};

// The function to minimise. Lower is better.
double value(const Surface& surface, double x, double y) {
  const double dx = x - surface.cx;
  const double dy = y - surface.cy;
  return surface.a * dx * dx + surface.b * dy * dy + surface.q * dy * dy * dy * dy;
}

// The slope at a position: how fast the value rises along x and along y. It points uphill.
std::pair<double, double> gradient(const Surface& surface, double x, double y) {
  const double dx = x - surface.cx;
  const double dy = y - surface.cy;
  return {2.0 * surface.a * dx, 2.0 * surface.b * dy + 4.0 * surface.q * dy * dy * dy};
}

// A way of turning the gradient where it stands into the step to take.
class Method {
 public:
  virtual ~Method() = default;
  virtual std::pair<double, double> step(double gx, double gy) = 0;
};

// Plain gradient descent: every step is the rate times the gradient, downhill.
class Plain : public Method {
 public:
  explicit Plain(double rate) : rate_(rate) {}

  std::pair<double, double> step(double gx, double gy) override { return {-rate_ * gx, -rate_ * gy}; }

 private:
  double rate_;
};

// Gradient descent with a velocity: each step keeps a fraction of the step before it.
class Momentum : public Method {
 public:
  Momentum(double rate, double keep) : rate_(rate), keep_(keep) {}

  std::pair<double, double> step(double gx, double gy) override {
    // Slopes that keep their sign add up; slopes that keep changing sign cancel.
    vx_ = keep_ * vx_ - rate_ * gx;
    vy_ = keep_ * vy_ - rate_ * gy;
    return {vx_, vy_};
  }

 private:
  double rate_, keep_;
  double vx_ = 0.0;
  double vy_ = 0.0;
};

// Adam: for each coordinate, a running mean of the slope divided by its typical size.
class Adam : public Method {
 public:
  Adam(double rate, double beta1, double beta2, double epsilon)
      : rate_(rate), beta1_(beta1), beta2_(beta2), epsilon_(epsilon) {}

  std::pair<double, double> step(double gx, double gy) override {
    weight1_ *= beta1_;
    weight2_ *= beta2_;
    const double slopes[2] = {gx, gy};
    double move[2] = {0.0, 0.0};
    for (int k = 0; k < 2; k++) {
      const double slope = slopes[k];
      mean_[k] = beta1_ * mean_[k] + (1.0 - beta1_) * slope;
      square_[k] = beta2_ * square_[k] + (1.0 - beta2_) * slope * slope;
      // Both means start at zero, which drags them low at first. Dividing by one
      // minus the weight undoes exactly that.
      const double mean = mean_[k] / (1.0 - weight1_);
      const double square = square_[k] / (1.0 - weight2_);
      move[k] = -rate_ * mean / (std::sqrt(square) + epsilon_);
    }
    return {move[0], move[1]};
  }

 private:
  double rate_, beta1_, beta2_, epsilon_;
  double mean_[2] = {0.0, 0.0};    // running mean of each slope
  double square_[2] = {0.0, 0.0};  // running mean of each slope squared
  double weight1_ = 1.0;           // beta1 to the power of the number of steps taken
  double weight2_ = 1.0;           // beta2 to the same power
};

// Run every method from the same start, one step each in turn. Return where each one ends.
//
// A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
std::vector<std::pair<double, double>> race(TracedPlane& plane, TracedPlot& chart, Tracer& t, const Surface& surface,
                                            std::pair<double, double> start, const std::vector<std::string>& names,
                                            const std::vector<std::unique_ptr<Method>>& methods, double tolerance,
                                            int max_steps) {
  const int count = static_cast<int>(methods.size());
  std::vector<double> xs(count, start.first);
  std::vector<double> ys(count, start.second);
  std::vector<bool> settled(count, false);
  std::vector<int> points;
  for (int k = 0; k < count; k++) {
    const int point = plane.add(xs[k], ys[k], names[k]);
    plane.group(point, k);
    plane.path(names[k] + " trail", {{xs[k], ys[k]}}, false, trail_colours[k % 3]);
    chart.add(names[k], 0, value(surface, xs[k], ys[k]));
    points.push_back(point);
  }

  int running = count;
  for (int step = 1; step <= max_steps; step++) {
    if (running == 0) break;
    t.set("step", step);
    for (int k = 0; k < count; k++) {
      if (settled[k]) continue;
      const auto [gx, gy] = gradient(surface, xs[k], ys[k]);
      if (std::sqrt(gx * gx + gy * gy) < tolerance) {
        settled[k] = true;
        running--;
        t.set(names[k] + " settled after", step - 1);
        continue;
      }

      const auto [dx, dy] = methods[k]->step(gx, gy);
      // A step that would leave the map stops at its edge.
      xs[k] = std::min(std::max(xs[k] + dx, plane.x_min()), plane.x_max());
      ys[k] = std::min(std::max(ys[k] + dy, plane.y_min()), plane.y_max());
      plane.move(points[k], xs[k], ys[k]);
      plane.extend(names[k] + " trail", xs[k], ys[k]);
      chart.add(names[k], step, value(surface, xs[k], ys[k]));
    }
  }

  std::vector<std::pair<double, double>> ends;
  for (int k = 0; k < count; k++) ends.emplace_back(xs[k], ys[k]);
  return ends;
}

void run(const Json& input, Tracer& t) {
  const Json& shape = input["surface"];
  const Surface surface{shape[0].as_double(), shape[1].as_double(), shape[2].as_double(), shape[3].as_double(),
                        shape[4].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return value(surface, x, y); });
  t.note("Lower is better: all three methods start together and look for the lowest ground");
  const std::vector<std::string> names{"plain", "momentum", "Adam"};
  TracedPlot chart = t.plot("value", names, "step", "value");
  std::vector<std::unique_ptr<Method>> methods;
  methods.push_back(std::make_unique<Plain>(input["rate"].as_double()));
  methods.push_back(std::make_unique<Momentum>(input["rate"].as_double(), input["momentum"].as_double()));
  methods.push_back(std::make_unique<Adam>(input["adam_rate"].as_double(), input["beta1"].as_double(),
                                           input["beta2"].as_double(), input["epsilon"].as_double()));
  race(plane, chart, t, surface, {input["start"][0].as_double(), input["start"][1].as_double()}, names, methods,
       input["tolerance"].as_double(), static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/momentum-and-adam", run)

}  // namespace
