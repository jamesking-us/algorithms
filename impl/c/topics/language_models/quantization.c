// Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs.
#include <math.h>

#include "algoviz/topic.h"

enum { FLOAT_BITS = 32 };  // the size of one weight before quantization

// The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0).
//
// The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
// is stretched to include 0.0 first, so that zero keeps an exact code.
static void calibrate(const double *weights, int n, int bits, double *scale_out, int *zero_point_out) {
  const int levels = (1 << bits) - 1;
  double low = 0.0;
  double high = 0.0;
  for (int i = 0; i < n; i++) {
    if (weights[i] < low) low = weights[i];
    if (weights[i] > high) high = weights[i];
  }
  double scale = (high - low) / levels;
  if (scale == 0.0) scale = 1.0;  // every weight is 0: any scale will do
  *scale_out = scale;
  *zero_point_out = (int)floor(-low / scale + 0.5);
}

// The code nearest to the weight, kept inside the range of codes.
static int quantize(double w, double scale, int zero_point, int bits) {
  const int levels = (1 << bits) - 1;
  const int code = (int)floor(w / scale + 0.5) + zero_point;
  const int capped = levels < code ? levels : code;
  return capped < 0 ? 0 : capped;
}

// The real number a code stands for.
static double dequantize(int code, double scale, int zero_point) { return (code - zero_point) * scale; }

// A linear model with one output: the weighted sum of the inputs.
static double output(const double *weights, const double *x, int n) {
  double total = 0.0;
  for (int i = 0; i < n; i++) total += weights[i] * x[i];
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Sign of the output flipped");
  AvGrid *table = av_grid(t, "weights", av_get(input, "weights"));
  const int n = av_grid_cols(table);
  double *weights = AV_NEW(double, n);
  for (int i = 0; i < n; i++) weights[i] = av_grid_real_value(table, 0, i);
  const AvJson *input_list = av_get(input, "inputs");
  const int ninputs = av_len(input_list);
  double **inputs = AV_NEW(double *, ninputs);
  for (int j = 0; j < ninputs; j++) inputs[j] = av_as_reals(av_at(input_list, j));
  const int *widths = av_as_ints(av_get(input, "bits"));
  const int nwidths = av_len(av_get(input, "bits"));
  const char **rows = AV_NEW(const char *, ninputs);
  for (int j = 0; j < ninputs; j++) rows[j] = av_format("x%d", j + 1);
  const char **names = AV_NEW(const char *, nwidths);
  for (int k = 0; k < nwidths; k++) names[k] = av_format("%d-bit", widths[k]);
  const char **columns = AV_NEW(const char *, nwidths + 1);
  columns[0] = "float";
  for (int k = 0; k < nwidths; k++) columns[k + 1] = names[k];
  AvGrid *outputs = av_table(t, "outputs", rows, ninputs, columns, nwidths + 1);
  AvPlot *chart = av_plot(t, "rounding error", names, nwidths, "weight", "absolute error");

  av_set(t, "memory (bits)", av_int(FLOAT_BITS * n));
  double *exact = AV_NEW(double, ninputs);
  for (int j = 0; j < ninputs; j++) exact[j] = output(weights, inputs[j], n);
  for (int j = 0; j < ninputs; j++) av_grid_set_real(outputs, j, 0, exact[j]);

  double *restored = AV_NEW(double, n);
  for (int k = 0; k < nwidths; k++) {
    const int bits = widths[k];
    double scale;
    int zero_point;
    calibrate(weights, n, bits, &scale, &zero_point);
    av_set(t, "bits", av_int(bits));
    av_set(t, "scale", av_real(scale));
    av_set(t, "zero point", av_int(zero_point));
    const int codes = av_grid_add_row(table, av_format("%s code", names[k]));
    const int values = av_grid_add_row(table, av_format("%s value", names[k]));
    double worst = 0.0;
    for (int i = 0; i < n; i++) {
      const int code = quantize(weights[i], scale, zero_point, bits);
      av_grid_set(table, codes, i, code);
      const double value = dequantize(code, scale, zero_point);
      av_grid_set_real(table, values, i, value);
      av_plot_add(chart, names[k], i + 1, fabs(value - weights[i]));
      restored[i] = value;
      if (worst < fabs(value - weights[i])) worst = fabs(value - weights[i]);
    }
    av_set(t, "memory (bits)", av_int(bits * n));
    av_set(t, "largest error", av_real(worst));
    // The same model with the restored weights: how far do its outputs move?
    for (int j = 0; j < ninputs; j++) {
      const double y = output(restored, inputs[j], n);
      av_grid_set_real(outputs, j, k + 1, y);
      if ((y >= 0.0) != (exact[j] >= 0.0)) av_grid_mark(outputs, j, k + 1, "pivot");
    }
  }
}

ALGOVIZ_TOPIC("language-models/quantization", run);
