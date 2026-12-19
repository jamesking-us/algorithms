// Integrated gradients: credit each input feature with its share of the change in a model's output.
//
// The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
// model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
// the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
// Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Names = std::vector<std::string>;

// f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the sigmoid
// as the link. Small enough that its gradient can be written out by hand.
struct Model {
  double bias;
  Vector weights;
  std::vector<std::vector<int>> members;
  bool sigmoid;

  explicit Model(const Json& spec)
      : bias(spec["bias"].as_double()), sigmoid(spec["link"].as_string() == "sigmoid") {
    for (const Json& term : spec["terms"].as_array()) {
      weights.push_back(term["weight"].as_double());
      members.push_back(term["of"].as_int_vector());
    }
  }

  double inner(const Vector& x) const {
    double total = bias;
    for (std::size_t k = 0; k < weights.size(); k++) {
      double product = weights[k];
      for (int i : members[k]) product *= x[static_cast<std::size_t>(i)];
      total += product;
    }
    return total;
  }

  double output(const Vector& x) const {
    const double z = inner(x);
    return sigmoid ? fmath::sigmoid(z) : z;
  }

  // ∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors.
  Vector gradient(const Vector& x) const {
    Vector slopes(x.size(), 0.0);
    for (std::size_t k = 0; k < weights.size(); k++) {
      for (int i : members[k]) {
        double product = weights[k];
        for (int other : members[k]) {
          if (other != i) product *= x[static_cast<std::size_t>(other)];
        }
        slopes[static_cast<std::size_t>(i)] += product;
      }
    }
    if (sigmoid) {
      const double s = fmath::sigmoid(inner(x));
      for (double& slope : slopes) slope *= s * (1.0 - s);
    }
    return slopes;
  }
};

// A non-negative number as text with three decimals, the same in every language.
std::string three_places(double x) {
  const int thousandths = static_cast<int>(x * 1000.0 + 0.5);
  return std::to_string(thousandths / 1000) + "." + std::to_string(thousandths / 100 % 10) +
         std::to_string(thousandths / 10 % 10) + std::to_string(thousandths % 10);
}

long factorial(int n) {
  long result = 1;
  for (int k = 2; k <= n; k++) result *= k;
  return result;
}

// Exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison.
Vector shapley(const Model& model, const Vector& point, const Vector& baseline) {
  const int n = static_cast<int>(point.size());
  Vector outputs;
  for (int coalition = 0; coalition < (1 << n); coalition++) {
    Vector mixed;
    for (int i = 0; i < n; i++) {
      mixed.push_back(((coalition >> i) & 1) == 1 ? point[static_cast<std::size_t>(i)] : baseline[static_cast<std::size_t>(i)]);
    }
    outputs.push_back(model.output(mixed));
  }
  Vector values(point.size(), 0.0);
  for (int i = 0; i < n; i++) {
    for (int coalition = 0; coalition < (1 << n); coalition++) {
      if (((coalition >> i) & 1) == 1) continue;
      int size = 0;
      for (int j = 0; j < n; j++) size += (coalition >> j) & 1;
      const double share =
          static_cast<double>(factorial(size) * factorial(n - size - 1)) / static_cast<double>(factorial(n));
      values[static_cast<std::size_t>(i)] += share * (outputs[static_cast<std::size_t>(coalition | (1 << i))] -
                                                      outputs[static_cast<std::size_t>(coalition)]);
    }
  }
  return values;
}

// The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha = 0.5/m, 1.5/m, ...,
// (m - 0.5)/m of the way from the baseline to the input.
Vector integrated_gradients(const Model& model, const Vector& point, const Vector& baseline, int steps,
                            const Names& names, TracedPlot& path, const std::string& path_series, TracedPlot& so_far) {
  const std::size_t n = point.size();
  Vector sums(n, 0.0);
  for (int k = 1; k <= steps; k++) {
    const double alpha = (k - 0.5) / steps;
    Vector between;
    for (std::size_t i = 0; i < n; i++) between.push_back(baseline[i] + alpha * (point[i] - baseline[i]));
    const Vector slopes = model.gradient(between);
    path.add(path_series, alpha, model.output(between));
    for (std::size_t i = 0; i < n; i++) {
      sums[i] += slopes[i];
      so_far.add(names[i], alpha, (point[i] - baseline[i]) * sums[i] / steps);
    }
  }
  Vector credits;
  for (std::size_t i = 0; i < n; i++) credits.push_back((point[i] - baseline[i]) * sums[i] / steps);
  return credits;
}

double magnitude(double x) { return x >= 0.0 ? x : -x; }

void run(const Json& input, Tracer& t) {
  Names names;
  for (const Json& name : input["features"].as_array()) names.push_back(name.as_string());
  const int n = static_cast<int>(names.size());
  const Model model(input["model"]);
  Vector point;
  for (const Json& value : input["point"].as_array()) point.push_back(value.as_double());
  const Json::Array& baselines = input["baselines"].as_array();
  const int steps = static_cast<int>(input["steps"].as_int());
  t.legend("target", "Gradient near zero, feature still matters");

  Names columns = {"input", "gradient", "grad x input"};
  for (const Json& b : baselines) {
    const std::string name = b["name"].as_string();
    columns.push_back("baseline " + name);
    columns.push_back("IG from " + name);
    columns.push_back("Shapley from " + name);
  }
  TracedGrid table = t.table("features", names, columns);
  const Vector slopes = model.gradient(point);
  double plain = 0.0;
  for (int i = 0; i < n; i++) {
    const auto k = static_cast<std::size_t>(i);
    table.set_real(i, 0, point[k]);
    table.set_real(i, 1, slopes[k]);
    table.set_real(i, 2, slopes[k] * point[k]);
    plain += slopes[k] * point[k];
  }
  t.set("sum of grad x input", plain);
  const double prediction = model.output(point);
  t.set("f(input)", prediction);

  Names series;
  for (const Json& b : baselines) series.push_back("from " + b["name"].as_string());
  TracedPlot path = t.plot("along the path", series, "alpha", "model output");
  path.reference("f(input)", prediction);
  t.note("Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at " +
         std::to_string(steps) + " points on the straight path from a baseline");

  for (std::size_t c = 0; c < baselines.size(); c++) {
    Vector baseline;
    for (const Json& value : baselines[c]["values"].as_array()) baseline.push_back(value.as_double());
    const std::string name = baselines[c]["name"].as_string();
    const int column = 3 + 3 * static_cast<int>(c);
    for (int i = 0; i < n; i++) table.set_real(i, column, baseline[static_cast<std::size_t>(i)]);
    const double start = model.output(baseline);
    path.reference("f(" + name + ")", start);
    TracedPlot so_far = t.plot("attribution from " + name, names, "alpha", "attribution so far");
    const Vector credits = integrated_gradients(model, point, baseline, steps, names, path, "from " + name, so_far);
    const Vector values = shapley(model, point, baseline);
    double total = 0.0;
    for (int i = 0; i < n; i++) {
      const auto k = static_cast<std::size_t>(i);
      table.set_real(i, column + 1, credits[k]);
      table.set_real(i, column + 2, values[k]);
      total += credits[k];
    }
    const double gap = prediction - start;
    t.set("f(input) - f(" + name + ")", gap);
    t.set("sum of IG from " + name, total);
    const double error = total >= gap ? total - gap : gap - total;
    if (error <= 0.01 * magnitude(gap) + 1e-9) {
      t.note("From " + name + ": the attributions add up to f(input) - f(" + name + "), as completeness promises");
    } else {
      t.note("From " + name + ": the attributions miss f(input) - f(" + name + ") by " + three_places(error) + ": " +
             std::to_string(steps) + " steps are too few for this path");
    }
    int flat = 0;
    for (int i = 0; i < n; i++) {
      const auto k = static_cast<std::size_t>(i);
      if (magnitude(slopes[k] * point[k]) < 0.01 && magnitude(credits[k]) >= 0.05) {
        table.mark(i, 2, "target");
        table.mark(i, column + 1, "target");
        flat++;
      }
    }
    const double miss = plain >= gap ? plain - gap : gap - plain;
    if (c == 0 && flat == 0 && miss > 0.01 * magnitude(gap) + 1e-9) {
      t.note("Gradient times input adds up to something else than f(input) - f(" + name +
             "): it carries no such guarantee");
    }
    if (flat > 0) {
      t.note("The model is saturated at the input: the gradient is almost flat there, so gradient times input gives " +
             std::to_string(flat) + " of the " + std::to_string(n) +
             " features almost no credit, though the path shows the output climbing as they move");
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/integrated-gradients", run)

}  // namespace
