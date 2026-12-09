// Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//
// The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
// each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
// an evaluation.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Line = std::vector<std::pair<double, double>>;

// sin x, or a polynomial whose coefficients[k] multiplies x to the power k.
struct Function {
  std::string kind;
  std::vector<double> coefficients;

  double at(double x) const {
    if (kind == "sine") {
      return fmath::sin(x);
    }
    double total = 0.0;
    for (int k = static_cast<int>(coefficients.size()) - 1; k >= 0; k--) {
      total = total * x + coefficients[k];
    }
    return total;
  }

  // The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's.
  double exact_integral(double a, double b) const {
    if (kind == "sine") {
      return fmath::cos(a) - fmath::cos(b);
    }
    return antiderivative(b) - antiderivative(a);
  }

  double antiderivative(double x) const {
    double total = 0.0;
    for (int k = static_cast<int>(coefficients.size()) - 1; k >= 0; k--) {
      total = total * x + coefficients[k] / (k + 1);
    }
    return total * x;
  }
};

// h times (half the first value, every value in between, half the last).
double trapezoid(const std::vector<double>& ys, double h) {
  double total = (ys.front() + ys.back()) / 2;
  for (std::size_t i = 1; i + 1 < ys.size(); i++) {
    total += ys[i];
  }
  return total * h;
}

// h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels.
double simpson(const std::vector<double>& ys, double h) {
  double total = ys.front() + ys.back();
  for (std::size_t i = 1; i + 1 < ys.size(); i++) {
    total += (i % 2 == 1 ? 4.0 : 2.0) * ys[i];
  }
  return total * h / 3;
}

// log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
double log_error(double estimate, double exact) {
  return fmath::log(std::max(std::fabs(estimate - exact), 1e-16)) / fmath::log(10.0);
}

// The panels as one closed line: up each side, along each straight top, and back along the axis.
Line trapezoid_outline(const std::vector<double>& xs, const std::vector<double>& ys) {
  Line outline = {{xs[0], 0.0}, {xs[0], ys[0]}};
  for (std::size_t i = 1; i < xs.size(); i++) {
    outline.push_back({xs[i], ys[i]});
    outline.push_back({xs[i], 0.0});
    if (i < xs.size() - 1) {
      outline.push_back({xs[i], ys[i]});
    }
  }
  return outline;
}

// Each pair of panels topped by the parabola through its three points, drawn as eight short pieces.
Line simpson_outline(const std::vector<double>& xs, const std::vector<double>& ys, double h) {
  Line outline = {{xs[0], 0.0}, {xs[0], ys[0]}};
  for (std::size_t i = 0; i + 2 < xs.size(); i += 2) {
    const double y0 = ys[i];
    const double y1 = ys[i + 1];
    const double y2 = ys[i + 2];
    for (int k = 1; k <= 8; k++) {
      const double s = k / 4.0;  // how far along the pair, in panels: 0 at its left end, 2 at its right
      const double y = y0 * (s - 1) * (s - 2) / 2 - y1 * s * (s - 2) + y2 * s * (s - 1) / 2;
      outline.push_back({xs[i] + s * h, y});
    }
    outline.push_back({xs[i + 2], 0.0});
    if (i + 2 < xs.size() - 1) {
      outline.push_back({xs[i + 2], ys[i + 2]});
    }
  }
  return outline;
}

// Return the trapezoid and Simpson estimates with max_panels panels, after showing every halving on the way.
std::pair<double, double> integrate(const Function& f, double a, double b, int max_panels, TracedPlane& plane,
                                    TracedGrid& table, TracedPlot& chart, Tracer& t) {
  const double exact = f.exact_integral(a, b);
  t.set("exact area", exact);
  std::vector<double> xs = {a, b};
  std::vector<double> ys = {f.at(a), f.at(b)};
  plane.add(a, ys[0]);
  plane.add(b, ys[1]);
  int panels = 1;
  int column = 0;
  std::pair<double, double> estimates = {0.0, 0.0};
  while (panels < max_panels) {
    panels *= 2;
    const double h = (b - a) / panels;
    // Keep the old points and evaluate f only at the midpoints between them.
    std::vector<double> new_xs = {a};
    std::vector<double> new_ys = {ys[0]};
    for (int i = 1; i <= panels; i++) {
      if (i % 2 == 0) {
        new_xs.push_back(xs[i / 2]);
        new_ys.push_back(ys[i / 2]);
      } else {
        const double x = a + i * h;
        const double y = f.at(x);
        const int point = plane.add(x, y);
        plane.probe(point);
        new_xs.push_back(x);
        new_ys.push_back(y);
      }
    }
    xs = new_xs;
    ys = new_ys;
    t.set("panels", panels);
    t.set("evaluations of f", panels + 1);
    const double by_trapezoid = trapezoid(ys, h);
    plane.path("parabolas", {});
    plane.path("trapezoids", trapezoid_outline(xs, ys), true, "frontier");
    table.set_real(0, column, by_trapezoid);
    table.set_real(1, column, std::fabs(by_trapezoid - exact));
    chart.add("trapezoid", panels, log_error(by_trapezoid, exact));
    const double by_simpson = simpson(ys, h);
    plane.path("parabolas", simpson_outline(xs, ys, h), true, "path");
    table.set_real(2, column, by_simpson);
    table.set_real(3, column, std::fabs(by_simpson - exact));
    chart.add("Simpson", panels, log_error(by_simpson, exact));
    estimates = {by_trapezoid, by_simpson};
    column++;
  }
  return estimates;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Trapezoids");
  t.legend("path", "Simpson's parabolas");
  Function f{input["function"].as_string(), {}};
  if (input.contains("coefficients")) {
    for (const Json& c : input["coefficients"].as_array()) {
      f.coefficients.push_back(c.as_double());
    }
  }
  const double a = input["a"].as_double();
  const double b = input["b"].as_double();
  const int max_panels = static_cast<int>(input["max_panels"].as_int());
  TracedPlane plane = t.plane("curve", input["plane"]);
  const int samples = 64;
  Line curve;
  for (int k = 0; k <= samples; k++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / samples;
    curve.push_back({x, f.at(x)});
  }
  plane.path("curve", curve);
  plane.path("axis", {{plane.x_min(), 0.0}, {plane.x_max(), 0.0}});
  std::vector<std::string> columns;
  for (int panels = 2; panels <= max_panels; panels *= 2) {
    columns.push_back(std::to_string(panels));
  }
  TracedGrid table = t.table("estimates", {"trapezoid", "trapezoid error", "Simpson", "Simpson error"}, columns);
  TracedPlot chart = t.plot("errors", {"trapezoid", "Simpson"}, "panels", "log10 error");
  integrate(f, a, b, max_panels, plane, table, chart, t);
}

ALGOVIZ_TOPIC("mathematics/numerical-integration", run)

}  // namespace
