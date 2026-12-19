// Causal multi-head attention: several attention heads read the same sentence side by side, each
// through its own query, key and value projections, so each can look for something different. The
// causal mask hides every later token from every head: a model that writes text must not see ahead.
//
// The projections are set by hand in the input so that each head's pattern is easy to name; a trained
// model learns its own, and they are rarely this tidy.
#include <math.h>

#include "algoviz/topic.h"

enum { ATTENDED = 25 };  // a weight of this many percent or more is highlighted

typedef AvReals Vec;

typedef struct {
  int rows;
  Vec *items;
} Matrix;

typedef struct {
  const char *name;
  Matrix query;
  Matrix key;
  Matrix value;
} Head;

// A projection matrix times an embedding.
static Vec project(const Matrix *matrix, const Vec *vector) {
  Vec out = {0};
  for (int r = 0; r < matrix->rows; r++) {
    const Vec *row = &matrix->items[r];
    double total = 0.0;
    for (int c = 0; c < vector->len; c++) total += row->items[c] * vector->items[c];
    av_push(&out, total);
  }
  return out;
}

static int percent(double weight) { return (int)floor(weight * 100.0 + 0.5); }

// The value to two decimal places, for display.
static double rounded(double value) { return floor(value * 100.0 + 0.5) / 100.0; }

// One head. Row i of `weights` says how much token i takes from each token; the result is
// the mix of the tokens' value vectors by those weights.
static Matrix attend(const Matrix *x, const Head *head, bool causal, AvGrid *weights) {
  const int n = x->rows;
  Vec *keys = AV_NEW(Vec, n > 0 ? n : 1);
  Vec *values = AV_NEW(Vec, n > 0 ? n : 1);
  for (int r = 0; r < n; r++) {
    keys[r] = project(&head->key, &x->items[r]);
    values[r] = project(&head->value, &x->items[r]);
  }
  Matrix mixed = {n, AV_NEW(Vec, n > 0 ? n : 1)};
  for (int i = 0; i < n; i++) {
    const Vec query = project(&head->query, &x->items[i]);
    const int seen = causal ? i + 1 : n;  // the causal mask: token i sees tokens 0..i only

    // Scores are dot products of the query with each visible key; a softmax turns them into weights.
    Vec scores = {0};
    for (int j = 0; j < seen; j++) {
      double dot = 0.0;
      for (int c = 0; c < query.len; c++) dot += query.items[c] * keys[j].items[c];
      av_push(&scores, dot);
    }
    double largest = scores.items[0];
    for (int j = 0; j < scores.len; j++) {
      if (scores.items[j] > largest) largest = scores.items[j];
    }
    Vec raised = {0};
    for (int j = 0; j < scores.len; j++) av_push(&raised, av_exp(scores.items[j] - largest));
    double total = 0.0;
    for (int j = 0; j < raised.len; j++) total += raised.items[j];

    Vec out = {0};
    for (int c = 0; c < values[0].len; c++) av_push(&out, 0.0);
    for (int j = 0; j < seen; j++) {
      const double weight = raised.items[j] / total;
      av_grid_set(weights, i, j, percent(weight));
      if (percent(weight) >= ATTENDED) av_grid_mark(weights, i, j, j > i ? "frontier" : "done");
      for (int c = 0; c < out.len; c++) out.items[c] += weight * values[j].items[c];
    }
    for (int j = seen; j < n; j++) av_grid_mark(weights, i, j, "rejected");
    mixed.items[i] = out;
  }
  return mixed;
}

static Matrix matrix_of(const AvJson *rows) {
  Matrix matrix = {av_len(rows), AV_NEW(Vec, av_len(rows) > 0 ? av_len(rows) : 1)};
  for (int r = 0; r < matrix.rows; r++) {
    const AvJson *row = av_at(rows, r);
    Vec values = {0};
    for (int c = 0; c < av_len(row); c++) av_push(&values, av_at_real(row, c));
    matrix.items[r] = values;
  }
  return matrix;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", av_format("Weight of %d%% or more", ATTENDED));
  av_legend(t, "rejected", "Masked: a later token");
  av_legend(t, "frontier", "Looks at a later token");
  const AvJson *token_list = av_get(input, "tokens");
  const int n = av_len(token_list);
  const char **tokens = av_as_strs(token_list);
  const Matrix x = matrix_of(av_get(input, "embeddings"));  // one vector per token: its position and what kind of word it is
  const AvJson *head_list = av_get(input, "heads");
  const int head_count = av_len(head_list);
  Head *heads = AV_NEW(Head, head_count > 0 ? head_count : 1);
  for (int h = 0; h < head_count; h++) {
    const AvJson *item = av_at(head_list, h);
    heads[h] = (Head){av_get_str(item, "name"), matrix_of(av_get(item, "query")), matrix_of(av_get(item, "key")),
                      matrix_of(av_get(item, "value"))};
  }
  const bool causal = av_get_bool(input, "causal");
  av_set(t, "causal mask", av_bool(causal));
  AvGrid **tables = AV_NEW(AvGrid *, head_count > 0 ? head_count : 1);
  for (int h = 0; h < head_count; h++) tables[h] = av_table(t, heads[h].name, tokens, n, tokens, n);
  AvStrs columns = {0};
  for (int h = 0; h < head_count; h++) {
    for (int c = 0; c < heads[h].value.rows; c++) {
      av_push(&columns, av_format("%d.%d", h + 1, c + 1));
    }
  }
  AvGrid *output = av_table(t, "output", tokens, n, columns.items, columns.len);

  // Every head works alone on the same embeddings; the layer's output puts their results side by side.
  int first = 0;
  for (int h = 0; h < head_count; h++) {
    av_set(t, "head", av_str(heads[h].name));
    const Matrix mixed = attend(&x, &heads[h], causal, tables[h]);
    for (int i = 0; i < n; i++) {
      const Vec *row = &mixed.items[i];
      for (int c = 0; c < row->len; c++) av_grid_set_real(output, i, first + c, rounded(row->items[c]));
    }
    first += heads[h].value.rows;
  }
}

ALGOVIZ_TOPIC("language-models/multi-head-attention", run);
