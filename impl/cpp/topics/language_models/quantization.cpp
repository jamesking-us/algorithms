// Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int FLOAT_BITS = 32;  // the size of one weight before quantization

// The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0).
//
// The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
// is stretched to include 0.0 first, so that zero keeps an exact code.
std::pair<double, int> calibrate(const std::vector<double>& weights, int bits) {
  const int levels = (1 << bits) - 1;
  double low = 0.0;
  double high = 0.0;
  for (double w : weights) {
    if (w < low) low = w;
    if (w > high) high = w;
  }
  double scale = (high - low) / levels;
  if (scale == 0.0) scale = 1.0;  // every weight is 0: any scale will do
  const int zero_point = static_cast<int>(std::floor(-low / scale + 0.5));
  return {scale, zero_point};
}

// The code nearest to the weight, kept inside the range of codes.
int quantize(double w, double scale, int zero_point, int bits) {
  const int levels = (1 << bits) - 1;
  const int code = static_cast<int>(std::floor(w / scale + 0.5)) + zero_point;
  return std::max(0, std::min(levels, code));
}

// The real number a code stands for.
double dequantize(int code, double scale, int zero_point) { return (code - zero_point) * scale; }

// A linear model with one output: the weighted sum of the inputs.
double output(const std::vector<double>& weights, const std::vector<double>& x) {
  double total = 0.0;
  for (std::size_t i = 0; i < weights.size(); i++) total += weights[i] * x[i];
  return total;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Sign of the output flipped");
  TracedGrid table = t.grid("weights", input["weights"]);
  const int n = table.cols();
  std::vector<double> weights;
  for (int i = 0; i < n; i++) weights.push_back(table.real_value(0, i));
  std::vector<std::vector<double>> inputs;
  for (const Json& row : input["inputs"].as_array()) {
    std::vector<double> x;
    for (const Json& value : row.as_array()) x.push_back(value.as_double());
    inputs.push_back(x);
  }
  const std::vector<int> widths = input["bits"].as_int_vector();
  std::vector<std::string> rows;
  for (std::size_t j = 0; j < inputs.size(); j++) rows.push_back("x" + std::to_string(j + 1));
  std::vector<std::string> names;
  for (int bits : widths) names.push_back(std::to_string(bits) + "-bit");
  std::vector<std::string> columns = {"float"};
  columns.insert(columns.end(), names.begin(), names.end());
  TracedGrid outputs = t.table("outputs", rows, columns);
  TracedPlot chart = t.plot("rounding error", names, "weight", "absolute error");

  t.set("memory (bits)", FLOAT_BITS * n);
  std::vector<double> exact;
  for (const std::vector<double>& x : inputs) exact.push_back(output(weights, x));
  for (int j = 0; j < static_cast<int>(inputs.size()); j++) outputs.set_real(j, 0, exact[j]);

  for (int k = 0; k < static_cast<int>(widths.size()); k++) {
    const int bits = widths[k];
    const auto [scale, zero_point] = calibrate(weights, bits);
    t.set("bits", bits);
    t.set("scale", scale);
    t.set("zero point", zero_point);
    const int codes = table.add_row(names[k] + " code");
    const int values = table.add_row(names[k] + " value");
    std::vector<double> restored;
    double worst = 0.0;
    for (int i = 0; i < n; i++) {
      const int code = quantize(weights[i], scale, zero_point, bits);
      table.set(codes, i, code);
      const double value = dequantize(code, scale, zero_point);
      table.set_real(values, i, value);
      chart.add(names[k], i + 1, std::fabs(value - weights[i]));
      restored.push_back(value);
      worst = std::max(worst, std::fabs(value - weights[i]));
    }
    t.set("memory (bits)", bits * n);
    t.set("largest error", worst);
    // The same model with the restored weights: how far do its outputs move?
    for (int j = 0; j < static_cast<int>(inputs.size()); j++) {
      const double y = output(restored, inputs[j]);
      outputs.set_real(j, k + 1, y);
      if ((y >= 0.0) != (exact[j] >= 0.0)) outputs.mark(j, k + 1, "pivot");
    }
  }
}

ALGOVIZ_TOPIC("language-models/quantization", run)

}  // namespace
