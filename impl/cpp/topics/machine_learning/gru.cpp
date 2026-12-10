// Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//
// At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
// own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
// between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
// from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
// with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> GATES = {"reset", "update", "candidate"};
const std::vector<std::string> ROWS = {"x", "reset r", "update z", "r * h", "candidate n", "hidden h"};

// w_x * x + w_h * h + bias, with the weights read from row `row`.
double weighted_sum(TracedGrid& weights, int row, double x, double h) {
  const double w_x = weights.get_real(row, 0);
  const double w_h = weights.get_real(row, 1);
  const double bias = weights.get_real(row, 2);
  return w_x * x + w_h * h + bias;
}

// Step k of the sequence: from the input and the state before, the new state.
double step(TracedGrid& weights, TracedGrid& table, int k, double x, double h) {
  const double r = fmath::sigmoid(weighted_sum(weights, 0, x, h));
  table.set_real(1, k, r);
  const double z = fmath::sigmoid(weighted_sum(weights, 1, x, h));
  table.set_real(2, k, z);
  const double seen = r * h;  // the part of the old state the candidate is allowed to see
  table.set_real(3, k, seen);
  const double n = fmath::tanh(weighted_sum(weights, 2, x, seen));
  table.set_real(4, k, n);
  h = z * h + (1.0 - z) * n;  // keep a fraction z of the old state, take the rest from the candidate
  table.set_real(5, k, h);
  return h;
}

void run(const Json& input, Tracer& t) {
  TracedGrid weights =
      t.grid("weights", Json(Json::Object{{"values", input["weights"]}, {"row_labels", Json(GATES)},
                                          {"col_labels", Json(std::vector<std::string>{"w_x", "w_h", "bias"})}}));
  // One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
  const Json::Array& xs = input["sequence"].as_array();
  const int steps = static_cast<int>(xs.size());
  Json::Array values;
  Json::Array inputs{Json()};
  for (const Json& x : xs) inputs.push_back(Json(x.as_double()));
  values.push_back(Json(inputs));
  for (std::size_t r = 1; r < ROWS.size(); r++) values.push_back(Json(Json::Array(static_cast<std::size_t>(steps + 1), Json())));
  std::vector<std::string> columns;
  for (int k = 0; k <= steps; k++) columns.push_back(std::to_string(k));
  TracedGrid table =
      t.grid("steps", Json(Json::Object{{"values", Json(values)}, {"row_labels", Json(ROWS)}, {"col_labels", Json(columns)}}));
  TracedPlot chart = t.plot("state", {"hidden h", "update z"}, "step", "value");
  double h = 0.0;
  table.set_real(5, 0, h);
  chart.add("hidden h", 0, h);
  for (int k = 1; k <= steps; k++) {
    const double x = table.get_real(0, k);
    h = step(weights, table, k, x, h);
    chart.add("hidden h", k, h);
    chart.add("update z", k, table.real_value(2, k));
  }
}

ALGOVIZ_TOPIC("machine-learning/gru", run)

}  // namespace
