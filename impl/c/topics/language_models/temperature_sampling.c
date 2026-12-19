// Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one.
#include <math.h>

#include "algoviz/topic.h"

// The colours of the outlines drawn for the temperatures being compared.
static const char *const COLOURS[4] = {"tree", "pivot", "target", "visited"};

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// Scale what is left so that it adds up to 1 again.
static double *renormalise(const double *p, int n) {
  double total = 0.0;
  for (int i = 0; i < n; i++) total += p[i];
  double *scaled = AV_NEW(double, n);
  for (int i = 0; i < n; i++) scaled[i] = p[i] / total;
  return scaled;
}

// Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything.
static double *softmax(const double *scores, int n, double temperature) {
  int top = 0;
  for (int i = 1; i < n; i++) {
    if (scores[i] > scores[top]) top = i;
  }
  double *raised = AV_NEW(double, n);
  if (temperature <= 0.0) {
    for (int i = 0; i < n; i++) raised[i] = i == top ? 1.0 : 0.0;
    return raised;
  }
  // Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
  for (int i = 0; i < n; i++) raised[i] = av_exp((scores[i] - scores[top]) / temperature);
  return renormalise(raised, n);
}

// The tokens that still have a chance, most likely first; equally likely ones in table order.
static AvInts ranked(const double *p, int n) {
  AvInts order = {0};
  for (int i = 0; i < n; i++) {
    if (p[i] > 0.0) {
      int at = order.len;
      while (at > 0 && p[order.items[at - 1]] < p[i]) at--;
      av_insert(&order, at, i);
    }
  }
  return order;
}

// Keep only the k most likely tokens.
static double *top_k(const double *p, int n, int k) {
  double *kept = AV_NEW(double, n);
  const AvInts order = ranked(p, n);
  for (int at = 0; at < k && at < order.len; at++) kept[order.items[at]] = p[order.items[at]];
  return renormalise(kept, n);
}

// Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus).
static double *top_p(const double *p, int n, double mass) {
  double *kept = AV_NEW(double, n);
  double total = 0.0;
  const AvInts order = ranked(p, n);
  for (int k = 0; k < order.len; k++) {
    const int i = order.items[k];
    kept[i] = p[i];
    total += p[i];
    if (total >= mass) break;
  }
  return renormalise(kept, n);
}

// The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order.
static int pick(const double *p, int n, double draw) {
  int chosen = -1;
  double cumulative = 0.0;
  for (int i = 0; i < n; i++) {
    if (p[i] > 0.0) {
      cumulative += p[i];
      chosen = i;
      if (draw < cumulative) break;
    }
  }
  return chosen;
}

// The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1.
// 2n + 2 points, as 4n + 4 numbers.
static const double *outline(const double *p, int n) {
  double *line = AV_NEW(double, 4 * n + 4);
  int at = 0;
  line[at++] = 0.0;
  line[at++] = 0.0;
  for (int i = 0; i < n; i++) {
    line[at++] = (double)i;
    line[at++] = p[i];
    line[at++] = (double)(i + 1);
    line[at++] = p[i];
  }
  line[at++] = (double)n;
  line[at++] = 0.0;
  return line;
}

// Add a row to the table for a distribution; a token that was cut off gets no number.
static void show(AvGrid *table, const char *label, const double *p, int n) {
  const int row = av_grid_add_row(table, label);
  for (int i = 0; i < n; i++) {
    if (p[i] > 0.0) av_grid_set_real(table, row, i, p[i]);
  }
}

// Mark the tokens that a cut-off removed.
static void cut(AvPlane *plane, const int *dots, const double *before, const double *after, int n) {
  AvInts gone = {0};
  for (int i = 0; i < n; i++) {
    if (before[i] > 0.0 && after[i] == 0.0) av_push(&gone, dots[i]);
  }
  if (gone.len > 0) av_plane_mark_all(plane, gone.items, gone.len, "rejected");
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *table = av_grid(t, "scores", av_get(input, "scores"));
  const AvJson *labels = av_get(av_get(input, "scores"), "col_labels");
  const char **tokens = av_as_strs(labels);
  const int n = av_len(labels);
  double *scores = AV_NEW(double, n);
  for (int i = 0; i < n; i++) scores[i] = av_grid_real_value(table, 0, i);
  AvPlane *plane = av_plane(t, "distribution", av_get(input, "plane"));
  int *dots = AV_NEW(int, n);
  for (int i = 0; i < n; i++) dots[i] = av_plane_add_labelled(plane, i + 0.5, 0.0, tokens[i], "dot");
  av_legend(t, "path", "Sampled from");
  av_legend(t, "rejected", "Cut off");

  // The same scores at several temperatures: low sharpens the distribution, high flattens it.
  const AvJson *compare = av_get(input, "compare");
  const int ncompared = av_len(compare);
  const double *compared = av_as_reals(compare);
  for (int k = 0; k < ncompared; k++) {
    const char *name = av_format("T = %s", decimal(compared[k]));
    const char *colour = COLOURS[k % 4];
    av_legend(t, colour, name);
    const double *p = softmax(scores, n, compared[k]);
    show(table, name, p, n);
    av_plane_path(plane, name, outline(p, n), 2 * n + 2, false, colour);
  }

  // The distribution to draw from: the chosen temperature, then the cut-offs.
  const double temperature = av_get_real(input, "temperature");
  av_set(t, "temperature", av_real(temperature));
  double *p = softmax(scores, n, temperature);
  bool shown = false;
  for (int k = 0; k < ncompared; k++) shown = shown || compared[k] == temperature;
  if (!shown) show(table, av_format("T = %s", decimal(temperature)), p, n);
  av_plane_path(plane, "sampled from", outline(p, n), 2 * n + 2, false, "path");
  const int k = (int)av_get_int(input, "top_k");
  if (0 < k && k < n) {
    av_set(t, "top-k", av_int(k));
    double *kept = top_k(p, n, k);
    cut(plane, dots, p, kept, n);
    p = kept;
    show(table, av_format("top-k %d", k), p, n);
    av_plane_path(plane, "sampled from", outline(p, n), 2 * n + 2, false, "path");
  }
  const double mass = av_get_real(input, "top_p");
  if (mass < 1.0) {
    av_set(t, "top-p", av_real(mass));
    double *kept = top_p(p, n, mass);
    cut(plane, dots, p, kept, n);
    p = kept;
    show(table, av_format("top-p %s", decimal(mass)), p, n);
    av_plane_path(plane, "sampled from", outline(p, n), 2 * n + 2, false, "path");
  }

  // The same prompt, sampled again and again.
  const int draws = (int)av_get_int(input, "draws");
  if (draws == 0) return;
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const char **numbers = AV_NEW(const char *, draws);
  for (int d = 0; d < draws; d++) numbers[d] = av_format("%d", d + 1);
  const char *rows[] = {"token"};
  AvGrid *outputs = av_table(t, "outputs", rows, 1, numbers, draws);
  const int tally = av_grid_add_row(table, "times drawn");
  int *counts = AV_NEW(int, n);
  for (int d = 0; d < draws; d++) {
    const double draw = av_prng_next_double(&prng);
    av_set(t, "draw", av_real(draw));
    const int chosen = pick(p, n, draw);
    av_plane_probe(plane, dots[chosen]);
    counts[chosen] += 1;
    av_grid_set(table, tally, chosen, counts[chosen]);
    av_grid_set_text(outputs, 0, d, tokens[chosen]);
  }
  int different = 0;
  for (int i = 0; i < n; i++) {
    if (counts[i] > 0) different++;
  }
  av_notef(t, "%d draws from the same scores gave %d different token%s", draws, different, different == 1 ? "" : "s");
}

ALGOVIZ_TOPIC("language-models/temperature-sampling", run);
