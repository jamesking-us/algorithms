// Rotary position encoding: a query at position m and a key at position n are each turned by an
// angle proportional to their position before their dot product is taken. The product then depends
// only on the distance n - m: move both by the same amount and the score does not change. Adding a
// position vector instead, the older way, gives a score that changes when both are moved.
//
// Only the position arithmetic is shown: the query and key vectors are given, no model computes them.
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

// The first columns of the scores table; the score is in the last.
enum { QUERY_AT = 0, KEY_AT = 1, DISTANCE = 2 };

static const char *const NO_ROWS[] = {""};

typedef struct {
  double x;
  double y;
} Vec;

typedef struct {
  Vec query;
  Vec key;
  double theta;
} Pair;

typedef struct {
  int m;
  int n;
} Case;

// The value to three decimal places, so that scores that differ only in the last bits read the same.
static double rounded(double value) { return floor(value * 1000.0 + 0.5) / 1000.0; }

// The vector turned anticlockwise by `angle`.
static Vec rotate(Vec v, double angle) {
  const double c = av_cos(angle);
  const double s = av_sin(angle);
  return (Vec){v.x * c - v.y * s, v.x * s + v.y * c};
}

// Rotary encoding: turn the vector by position * theta.
static Vec rotary(Vec v, int position, double theta) { return rotate(v, position * theta); }

// Absolute encoding: add the position's own vector, (cos, sin) of position * theta.
static Vec additive(Vec v, int position, double theta) {
  const double c = av_cos(position * theta);
  const double s = av_sin(position * theta);
  return (Vec){v.x + c, v.y + s};
}

static Vec encode(Vec v, int position, double theta, const char *mode) {
  return strcmp(mode, "rotary") == 0 ? rotary(v, position, theta) : additive(v, position, theta);
}

// The attention score of a query at position m with a key at position n: the dot products of
// the encoded pairs, added up.
static double score(const Pair *pairs, int count, int m, int n, const char *mode) {
  double total = 0.0;
  for (int p = 0; p < count; p++) {
    const Vec q = encode(pairs[p].query, m, pairs[p].theta, mode);
    const Vec k = encode(pairs[p].key, n, pairs[p].theta, mode);
    total += q.x * k.x + q.y * k.y;
  }
  return total;
}

// Score every case, showing each pair's query and key where the encoding puts them.
static double *compare(const Pair *pairs, int count, const Case *cases, int case_count, const char *mode,
                       AvPlane **planes, AvGrid *table, AvPlot *chart) {
  int *query_dots = AV_NEW(int, count > 0 ? count : 1);
  int *key_dots = AV_NEW(int, count > 0 ? count : 1);
  for (int p = 0; p < count; p++) {
    query_dots[p] = av_plane_add_labelled(planes[p], pairs[p].query.x, pairs[p].query.y, "q", "diamond");
    key_dots[p] = av_plane_add_labelled(planes[p], pairs[p].key.x, pairs[p].key.y, "k", "dot");
  }
  const int last = av_grid_cols(table) - 1;  // the column of the score
  double *scores = AV_NEW(double, case_count > 0 ? case_count : 1);
  for (int i = 0; i < case_count; i++) {
    const int m = cases[i].m;
    const int n = cases[i].n;
    const int row = av_grid_add_row(table, av_format("%d", i + 1));
    av_grid_set(table, row, QUERY_AT, m);
    av_grid_set(table, row, KEY_AT, n);
    av_grid_set(table, row, DISTANCE, n - m);
    for (int p = 0; p < count; p++) {
      const Vec q = encode(pairs[p].query, m, pairs[p].theta, mode);
      const Vec k = encode(pairs[p].key, n, pairs[p].theta, mode);
      av_plane_move(planes[p], query_dots[p], q.x, q.y);
      const double query_line[] = {0.0, 0.0, q.x, q.y};
      av_plane_path(planes[p], "query", query_line, 2, false, "pivot");
      av_plane_move(planes[p], key_dots[p], k.x, k.y);
      const double key_line[] = {0.0, 0.0, k.x, k.y};
      av_plane_path(planes[p], "key", key_line, 2, false, "tree");
      av_plane_pair(planes[p], query_dots[p], key_dots[p]);
      if (count > 1) av_grid_set_real(table, row, DISTANCE + 1 + p, rounded(q.x * k.x + q.y * k.y));
    }
    const double value = rounded(score(pairs, count, m, n, mode));
    scores[i] = value;
    av_grid_set_real(table, row, last, value);
    // Does this case score the same as an earlier one with the same distance between the positions?
    for (int j = 0; j < i; j++) {
      if (cases[j].n - cases[j].m == n - m) {
        av_grid_mark(table, row, last, scores[j] == value ? "done" : "rejected");
        break;
      }
    }
    av_plot_add(chart, "score", (double)(i + 1), value);
  }
  return scores;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Query");
  av_legend(t, "tree", "Key");
  av_legend(t, "done", "Same distance, same score");
  av_legend(t, "rejected", "Same distance, different score");
  const AvJson *items = av_get(input, "pairs");
  const int count = av_len(items);
  Pair *pairs = AV_NEW(Pair, count > 0 ? count : 1);
  for (int p = 0; p < count; p++) {
    const AvJson *item = av_at(items, p);
    Pair pair;
    pair.query = (Vec){av_at_real(av_get(item, "query"), 0), av_at_real(av_get(item, "query"), 1)};
    pair.key = (Vec){av_at_real(av_get(item, "key"), 0), av_at_real(av_get(item, "key"), 1)};
    pair.theta = av_get_real(item, "theta");
    pairs[p] = pair;
  }
  const char *mode = av_get_str(input, "mode");
  AvPlane **planes = AV_NEW(AvPlane *, count > 0 ? count : 1);
  AvStrs columns = {0};
  av_push(&columns, "query at");
  av_push(&columns, "key at");
  av_push(&columns, "distance");
  for (int p = 0; p < count; p++) {
    planes[p] = av_plane(t, count > 1 ? av_format("pair %d", p + 1) : "vectors", av_get(input, "plane"));
    if (count > 1) av_push(&columns, av_format("pair %d", p + 1));
  }
  av_push(&columns, "score");
  AvGrid *table = av_table(t, "scores", NO_ROWS, 0, columns.items, columns.len);
  static const char *const SERIES[] = {"score"};
  AvPlot *chart = av_plot(t, "score of each case", SERIES, 1, "case", "score");
  av_set(t, "encoding", av_str(mode));
  const AvJson *case_items = av_get(input, "cases");
  const int case_count = av_len(case_items);
  Case *cases = AV_NEW(Case, case_count > 0 ? case_count : 1);
  for (int i = 0; i < case_count; i++) {
    const AvJson *item = av_at(case_items, i);
    cases[i] = (Case){(int)av_at_int(item, 0), (int)av_at_int(item, 1)};
  }
  compare(pairs, count, cases, case_count, mode, planes, table, chart);
}

ALGOVIZ_TOPIC("language-models/rotary-position-encoding", run);
