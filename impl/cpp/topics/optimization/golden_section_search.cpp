// Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
// which the interior point that survives a step sits exactly where the next step needs it.
constexpr double INV_PHI = 0.6180339887498949;

// The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule).
double value(const std::vector<double>& coefficients, double x) {
  double total = 0.0;
  for (int k = static_cast<int>(coefficients.size()) - 1; k >= 0; k--) total = total * x + coefficients[k];
  return total;
}

// Shrink [a, b] until it is narrower than the tolerance. Return its midpoint.
double golden_section_search(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<double>& coefficients,
                             double a, double b, double tolerance, int max_steps) {
  const double baseline = plane.y_min();
  const int left = plane.add(a, baseline, "a", "diamond");
  const int right = plane.add(b, baseline, "b", "diamond");
  plane.path("bracket", {{a, baseline}, {b, baseline}}, false, "frontier");
  // Two interior points, each the golden share of the bracket in from one end.
  double c = b - INV_PHI * (b - a);
  double d = a + INV_PHI * (b - a);
  double fc = value(coefficients, c);
  double fd = value(coefficients, d);
  const int inner_c = plane.add(c, fc, "c");
  plane.probe(inner_c);
  const int inner_d = plane.add(d, fd, "d");
  plane.probe(inner_d);
  int evaluations = 2;
  t.set("evaluations", evaluations);
  chart.add("width", 0, b - a);

  for (int step = 1; step <= max_steps; step++) {
    if (b - a < tolerance) break;
    t.set("step", step);
    plane.pair(inner_c, inner_d);
    if (fc < fd) {
      // The minimum cannot lie right of d: d becomes the new right end, c the new d.
      b = d;
      plane.move(right, b, baseline);
      d = c;
      fd = fc;
      plane.move(inner_d, d, fd);
      c = b - INV_PHI * (b - a);
      fc = value(coefficients, c);
      plane.move(inner_c, c, fc);
      plane.probe(inner_c);
    } else {
      // The minimum cannot lie left of c: c becomes the new left end, d the new c.
      a = c;
      plane.move(left, a, baseline);
      c = d;
      fc = fd;
      plane.move(inner_c, c, fc);
      d = a + INV_PHI * (b - a);
      fd = value(coefficients, d);
      plane.move(inner_d, d, fd);
      plane.probe(inner_d);
    }
    evaluations++;
    t.set("evaluations", evaluations);
    plane.path("bracket", {{a, baseline}, {b, baseline}}, false, "frontier");
    chart.add("width", step, b - a);
  }

  if (b - a >= tolerance) t.note("Reached the steps limit, " + std::to_string(max_steps));
  const double middle = (a + b) / 2.0;
  const int answer = plane.add(middle, value(coefficients, middle), "minimum", "diamond");
  plane.mark(answer, "path");
  t.set("minimum at", middle);
  return middle;
}

void run(const Json& input, Tracer& t) {
  std::vector<double> coefficients;
  for (const Json& c : input["coefficients"].as_array()) coefficients.push_back(c.as_double());
  TracedPlane plane = t.plane("function", input["plane"]);
  const double a = input["bracket"][0].as_double();
  const double b = input["bracket"][1].as_double();
  // The curve itself, for the reader. The search sees only the values it asks for.
  const int samples = 48;
  std::vector<std::pair<double, double>> curve;
  for (int k = 0; k <= samples; k++) {
    const double x = a + (b - a) * k / samples;
    curve.emplace_back(x, value(coefficients, x));
  }
  plane.path("f(x)", curve);
  TracedPlot chart = t.plot("bracket", {"width"}, "step", "width of the bracket");
  golden_section_search(plane, chart, t, coefficients, a, b, input["tolerance"].as_double(),
                        static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/golden-section-search", run);

}  // namespace
