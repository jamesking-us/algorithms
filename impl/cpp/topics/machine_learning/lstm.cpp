// LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//
// At every step the cell reads the input x and its own previous output h, and computes four numbers, each
// from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
// and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
// what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
// forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> GATES = {"forget", "input", "candidate", "output"};
const std::vector<std::string> ROWS = {"x", "forget f", "input i", "candidate g", "output o", "cell c", "hidden h"};

// The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row `row`.
double gate(TracedGrid& weights, int row, double x, double h) {
  const double w_x = weights.get_real(row, 0);
  const double w_h = weights.get_real(row, 1);
  const double bias = weights.get_real(row, 2);
  return w_x * x + w_h * h + bias;
}

// Step k of the sequence: from the input and the state before, the new cell state and output.
void step(TracedGrid& weights, TracedGrid& table, int k, double x, double& c, double& h) {
  const double f = fmath::sigmoid(gate(weights, 0, x, h));
  table.set_real(1, k, f);
  const double i = fmath::sigmoid(gate(weights, 1, x, h));
  table.set_real(2, k, i);
  const double g = fmath::tanh(gate(weights, 2, x, h));
  table.set_real(3, k, g);
  const double o = fmath::sigmoid(gate(weights, 3, x, h));
  table.set_real(4, k, o);
  c = f * c + i * g;  // keep part of the old memory, write part of the candidate
  table.set_real(5, k, c);
  h = o * fmath::tanh(c);  // show part of the memory
  table.set_real(6, k, h);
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
  TracedPlot chart = t.plot("state", {"cell c", "hidden h"}, "step", "value");
  double c = 0.0;
  double h = 0.0;
  table.set_real(5, 0, c);
  table.set_real(6, 0, h);
  chart.add("cell c", 0, c);
  chart.add("hidden h", 0, h);
  for (int k = 1; k <= steps; k++) {
    const double x = table.get_real(0, k);
    step(weights, table, k, x, c, h);
    chart.add("cell c", k, c);
    chart.add("hidden h", k, h);
  }
}

ALGOVIZ_TOPIC("machine-learning/lstm", run)

}  // namespace
