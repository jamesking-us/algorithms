// Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//
// At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
// own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
// between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
// from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
// with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
#include "algoviz/topic.h"

static const char *const GATES[] = {"reset", "update", "candidate"};
static const char *const ROWS[] = {"x", "reset r", "update z", "r * h", "candidate n", "hidden h"};
enum { ROW_COUNT = 6 };

// w_x * x + w_h * h + bias, with the weights read from row `row`.
static double weighted_sum(AvGrid *weights, int row, double x, double h) {
  const double w_x = av_grid_get_real(weights, row, 0);
  const double w_h = av_grid_get_real(weights, row, 1);
  const double bias = av_grid_get_real(weights, row, 2);
  return w_x * x + w_h * h + bias;
}

// Step k of the sequence: from the input and the state before, the new state.
static double step(AvGrid *weights, AvGrid *table, int k, double x, double h) {
  const double r = av_sigmoid(weighted_sum(weights, 0, x, h));
  av_grid_set_real(table, 1, k, r);
  const double z = av_sigmoid(weighted_sum(weights, 1, x, h));
  av_grid_set_real(table, 2, k, z);
  const double seen = r * h;  // the part of the old state the candidate is allowed to see
  av_grid_set_real(table, 3, k, seen);
  const double n = av_tanh(weighted_sum(weights, 2, x, seen));
  av_grid_set_real(table, 4, k, n);
  h = z * h + (1.0 - z) * n;  // keep a fraction z of the old state, take the rest from the candidate
  av_grid_set_real(table, 5, k, h);
  return h;
}

static void run(const AvJson *input, AvTracer *t) {
  AvJson *weights_spec = av_json_object();
  av_json_put(weights_spec, "values", av_json(av_get(input, "weights")));
  av_json_put(weights_spec, "row_labels", av_str_list(GATES, 3));
  av_json_put(weights_spec, "col_labels", av_str_list(((const char *[]){"w_x", "w_h", "bias"}), 3));
  AvGrid *weights = av_grid(t, "weights", weights_spec);
  // One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
  const AvJson *xs = av_get(input, "sequence");
  const int steps = av_len(xs);
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  AvJson *inputs = av_json_push(values, av_json(av_json_array()));
  av_json_push(inputs, av_null());
  for (int k = 0; k < steps; k++) av_json_push(inputs, av_real(av_at_real(xs, k)));
  for (int r = 1; r < ROW_COUNT; r++) {
    AvJson *row = av_json_push(values, av_json(av_json_array()));
    for (int k = 0; k <= steps; k++) av_json_push(row, av_null());
  }
  const char **columns = AV_NEW(const char *, steps + 1);
  for (int k = 0; k <= steps; k++) columns[k] = av_format("%d", k);
  av_json_put(spec, "row_labels", av_str_list(ROWS, ROW_COUNT));
  av_json_put(spec, "col_labels", av_str_list(columns, steps + 1));
  AvGrid *table = av_grid(t, "steps", spec);
  AvPlot *chart = av_plot(t, "state", ((const char *[]){"hidden h", "update z"}), 2, "step", "value");
  double h = 0.0;
  av_grid_set_real(table, 5, 0, h);
  av_plot_add(chart, "hidden h", 0, h);
  for (int k = 1; k <= steps; k++) {
    const double x = av_grid_get_real(table, 0, k);
    h = step(weights, table, k, x, h);
    av_plot_add(chart, "hidden h", k, h);
    av_plot_add(chart, "update z", k, av_grid_real_value(table, 2, k));
  }
}

ALGOVIZ_TOPIC("machine-learning/gru", run);
