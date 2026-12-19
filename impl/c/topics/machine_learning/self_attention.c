// Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.
#include "algoviz/topic.h"

static const double SCALE = 0.5;  // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

static void mark_row(AvGrid *table, int row, const char *state) {
  for (int c = 0; c < av_grid_cols(table); c++) av_grid_mark(table, row, c, state);
}

// The tables of the computation.
typedef struct {
  AvGrid *queries;
  AvGrid *keys;
  AvGrid *values;
  AvGrid *scores;
  AvGrid *weights;
  AvGrid *output;
} Tables;

// Fill `output` row by row: row i is the mix of the value rows, weighted by how well query i matches each key.
//
// With `causal` a token may only look at itself and the tokens before it, as in a model that writes text.
static void attention(const Tables *g, AvTracer *t, bool causal) {
  const int n = av_grid_rows(g->queries);
  const int d = av_grid_cols(g->queries);
  for (int i = 0; i < n; i++) {
    mark_row(g->queries, i, "active");
    const int seen = causal ? i + 1 : n;

    // Scores: the dot product of query i with every key, scaled by 1/√d.
    for (int j = 0; j < n; j++) {
      if (j >= seen) {
        av_grid_mark(g->scores, i, j, "rejected");  // a later token: masked out
        av_grid_mark(g->weights, i, j, "rejected");
        continue;
      }
      double dot = 0.0;
      for (int c = 0; c < d; c++) dot += av_grid_real_value(g->queries, i, c) * av_grid_real_value(g->keys, j, c);
      av_grid_set_real(g->scores, i, j, dot * SCALE);
    }

    // Softmax along the row. Subtracting the largest score first keeps exp from overflowing
    // and changes nothing else: the common factor cancels when the row is divided by its sum.
    double largest = av_grid_real_value(g->scores, i, 0);
    for (int j = 1; j < seen; j++) {
      if (largest < av_grid_real_value(g->scores, i, j)) largest = av_grid_real_value(g->scores, i, j);
    }
    av_set(t, "largest score", av_real(largest));
    double total = 0.0;
    for (int j = 0; j < seen; j++) {
      const double raised = av_exp(av_grid_get_real(g->scores, i, j) - largest);
      av_grid_set_real(g->weights, i, j, raised);
      total += raised;
    }
    av_set(t, "row sum", av_real(total));
    for (int j = 0; j < seen; j++) av_grid_set_real(g->weights, i, j, av_grid_real_value(g->weights, i, j) / total);

    // The output for token i: each value row times its weight, added up.
    for (int c = 0; c < d; c++) {
      double mixed = 0.0;
      for (int j = 0; j < seen; j++) mixed += av_grid_real_value(g->weights, i, j) * av_grid_real_value(g->values, j, c);
      av_grid_set_real(g->output, i, c, mixed);
    }
    mark_row(g->queries, i, "idle");
  }
  av_set(t, "largest score", av_null());
  av_set(t, "row sum", av_null());
}

static void run(const AvJson *input, AvTracer *t) {
  Tables g;
  g.queries = av_grid(t, "queries", av_get(input, "queries"));
  g.keys = av_grid(t, "keys", av_get(input, "keys"));
  g.values = av_grid(t, "values", av_get(input, "values"));
  const AvJson *tokens = av_get(av_get(input, "queries"), "row_labels");
  const AvJson *columns = av_get(av_get(input, "values"), "col_labels");
  g.scores = av_table(t, "scores", av_as_strs(tokens), av_len(tokens), av_as_strs(tokens), av_len(tokens));
  g.weights = av_table(t, "weights", av_as_strs(tokens), av_len(tokens), av_as_strs(tokens), av_len(tokens));
  g.output = av_table(t, "output", av_as_strs(tokens), av_len(tokens), av_as_strs(columns), av_len(columns));
  const bool causal = av_get_bool(input, "causal");
  av_set(t, "causal", av_bool(causal));
  attention(&g, t, causal);
}

ALGOVIZ_TOPIC("machine-learning/self-attention", run);
