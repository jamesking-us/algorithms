// LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//
// At every step the cell reads the input x and its own previous output h, and computes four numbers, each
// from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
// and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
// what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
// forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
#include "algoviz/topic.h"

static const char *const GATES[] = {"forget", "input", "candidate", "output"};
static const char *const ROWS[] = {"x", "forget f", "input i", "candidate g", "output o", "cell c", "hidden h"};
enum { ROW_COUNT = 7 };

// The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row `row`.
static double gate(AvGrid *weights, int row, double x, double h) {
  const double w_x = av_grid_get_real(weights, row, 0);
  const double w_h = av_grid_get_real(weights, row, 1);
  const double bias = av_grid_get_real(weights, row, 2);
  return w_x * x + w_h * h + bias;
}

// Step k of the sequence: from the input and the state before, the new cell state and output.
static void step(AvGrid *weights, AvGrid *table, int k, double x, double *c, double *h) {
  const double f = av_sigmoid(gate(weights, 0, x, *h));
  av_grid_set_real(table, 1, k, f);
  const double i = av_sigmoid(gate(weights, 1, x, *h));
  av_grid_set_real(table, 2, k, i);
  const double g = av_tanh(gate(weights, 2, x, *h));
  av_grid_set_real(table, 3, k, g);
  const double o = av_sigmoid(gate(weights, 3, x, *h));
  av_grid_set_real(table, 4, k, o);
  *c = f * *c + i * g;  // keep part of the old memory, write part of the candidate
  av_grid_set_real(table, 5, k, *c);
  *h = o * av_tanh(*c);  // show part of the memory
  av_grid_set_real(table, 6, k, *h);
}

static void run(const AvJson *input, AvTracer *t) {
  AvJson *weights_spec = av_json_object();
  av_json_put(weights_spec, "values", av_json(av_get(input, "weights")));
  av_json_put(weights_spec, "row_labels", av_str_list(GATES, 4));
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
  const char *series[] = {"cell c", "hidden h"};
  AvPlot *chart = av_plot(t, "state", series, 2, "step", "value");
  double c = 0.0;
  double h = 0.0;
  av_grid_set_real(table, 5, 0, c);
  av_grid_set_real(table, 6, 0, h);
  av_plot_add(chart, "cell c", 0, c);
  av_plot_add(chart, "hidden h", 0, h);
  for (int k = 1; k <= steps; k++) {
    const double x = av_grid_get_real(table, 0, k);
    step(weights, table, k, x, &c, &h);
    av_plot_add(chart, "cell c", k, c);
    av_plot_add(chart, "hidden h", k, h);
  }
}

ALGOVIZ_TOPIC("machine-learning/lstm", run);
