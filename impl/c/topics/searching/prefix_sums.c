// Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).
#include "algoviz/topic.h"

// prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0.
static void build_prefix(AvArray *values, AvArray *prefix) {
  av_array_set(prefix, 0, 0);
  for (int i = 0; i < av_array_size(values); i++) {
    int value = av_array_get(values, i);
    int before = av_array_get(prefix, i);
    av_array_set(prefix, i + 1, before + value);
  }
}

// values[lo] + ... + values[hi], from two entries of the prefix array.
static int range_sum(AvArray *values, AvArray *prefix, AvTracer *t, int lo, int hi) {
  av_array_range(values, "query", lo, hi);
  av_array_pointer(prefix, "hi + 1", hi + 1);
  av_array_pointer(prefix, "lo", lo);
  int upto_hi = av_array_get(prefix, hi + 1);
  int before_lo = av_array_get(prefix, lo);
  int total = upto_hi - before_lo;
  av_set(t, "sum", av_int(total));
  return total;
}

typedef struct {
  int lo;
  int hi;
  int delta;
} Update;

// Add delta to values[lo .. hi] for each update, at O(1) per update.
static void apply_updates(AvArray *values, AvTracer *t, const Update *updates, int count) {
  int n = av_array_size(values);
  AvArray *diff = av_array(t, "difference", AV_NEW(int, n + 1), n + 1);
  // diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
  int previous = 0;
  for (int i = 0; i < n; i++) {
    int value = av_array_get(values, i);
    av_array_set(diff, i, value - previous);
    previous = value;
  }
  for (int u = 0; u < count; u++) {
    const Update *update = &updates[u];
    av_set(t, "delta", av_int(update->delta));
    av_array_range(values, "update", update->lo, update->hi);
    int start = av_array_get(diff, update->lo);
    av_array_set(diff, update->lo, start + update->delta);  // from lo on, everything rises by delta
    int stop = av_array_get(diff, update->hi + 1);
    av_array_set(diff, update->hi + 1, stop - update->delta);  // and from hi + 1 on it falls back
  }
  av_array_range(values, "update", 1, 0);
  // One pass of prefix sums turns the differences back into values.
  int running = 0;
  for (int i = 0; i < n; i++) {
    int step = av_array_get(diff, i);
    running += step;
    av_array_set(values, i, running);
  }
}

// prefix[r][c] becomes the sum of the table's top-left r rows by c columns.
static void build_prefix_2d(AvGrid *table, AvGrid *prefix) {
  for (int r = 0; r <= av_grid_rows(table); r++) {
    av_grid_set(prefix, r, 0, 0);
  }
  for (int c = 1; c <= av_grid_cols(table); c++) {
    av_grid_set(prefix, 0, c, 0);
  }
  for (int r = 1; r <= av_grid_rows(table); r++) {
    for (int c = 1; c <= av_grid_cols(table); c++) {
      int cell = av_grid_get(table, r - 1, c - 1);
      int above = av_grid_get(prefix, r - 1, c);
      int left = av_grid_get(prefix, r, c - 1);
      int corner = av_grid_get(prefix, r - 1, c - 1);  // counted twice, in above and in left
      av_grid_set(prefix, r, c, cell + above + left - corner);
    }
  }
}

typedef struct {
  int r1;
  int c1;
  int r2;
  int c2;
} Rectangle;

// The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table.
static int rectangle_sum(AvGrid *table, AvGrid *prefix, AvTracer *t, const Rectangle *q) {
  for (int r = q->r1; r <= q->r2; r++) {
    for (int c = q->c1; c <= q->c2; c++) {
      av_grid_mark(table, r, c, "frontier");
    }
  }
  int whole = av_grid_get(prefix, q->r2 + 1, q->c2 + 1);
  av_grid_mark(prefix, q->r2 + 1, q->c2 + 1, "path");
  int above = av_grid_get(prefix, q->r1, q->c2 + 1);
  av_grid_mark(prefix, q->r1, q->c2 + 1, "rejected");
  int left = av_grid_get(prefix, q->r2 + 1, q->c1);
  av_grid_mark(prefix, q->r2 + 1, q->c1, "rejected");
  int corner = av_grid_get(prefix, q->r1, q->c1);
  av_grid_mark(prefix, q->r1, q->c1, "path");  // subtracted twice, so added back once
  int total = whole - above - left + corner;
  av_set(t, "sum", av_int(total));
  return total;
}

static void clear_rectangle(AvGrid *table, AvGrid *prefix, const Rectangle *q) {
  for (int r = q->r1; r <= q->r2; r++) {
    for (int c = q->c1; c <= q->c2; c++) {
      av_grid_mark(table, r, c, "idle");
    }
  }
  av_grid_mark(prefix, q->r2 + 1, q->c2 + 1, "idle");
  av_grid_mark(prefix, q->r1, q->c2 + 1, "idle");
  av_grid_mark(prefix, q->r2 + 1, q->c1, "idle");
  av_grid_mark(prefix, q->r1, q->c1, "idle");
}

static const char **numbered(int count) {
  const char **labels = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) {
    labels[i] = av_format("%d", i);
  }
  return labels;
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "values")) {
    AvArray *values = av_array_json(t, "values", av_get(input, "values"));
    const AvJson *queries = av_get(input, "queries");
    if (av_len(queries) > 0) {
      int n = av_array_size(values);
      AvArray *prefix = av_array(t, "prefix", AV_NEW(int, n + 1), n + 1);
      build_prefix(values, prefix);
      for (int k = 0; k < av_len(queries); k++) {
        const AvJson *query = av_at(queries, k);
        range_sum(values, prefix, t, (int)av_at_int(query, 0), (int)av_at_int(query, 1));
      }
      av_array_range(values, "query", 1, 0);
    }
    const AvJson *items = av_get(input, "updates");
    int count = av_len(items);
    Update *updates = AV_NEW(Update, count);
    for (int k = 0; k < count; k++) {
      const AvJson *update = av_at(items, k);
      updates[k] = (Update){(int)av_at_int(update, 0), (int)av_at_int(update, 1), (int)av_at_int(update, 2)};
    }
    if (count > 0) apply_updates(values, t, updates, count);
  }
  if (av_has(input, "table")) {
    AvGrid *table = av_grid(t, "table", av_get(input, "table"));
    int rows = av_grid_rows(table) + 1;
    int cols = av_grid_cols(table) + 1;
    AvGrid *prefix_table = av_table(t, "prefix", numbered(rows), rows, numbered(cols), cols);
    build_prefix_2d(table, prefix_table);
    const AvJson *items = av_get(input, "rectangles");
    int count = av_len(items);
    Rectangle *rectangles = AV_NEW(Rectangle, count);
    for (int k = 0; k < count; k++) {
      const AvJson *q = av_at(items, k);
      rectangles[k] = (Rectangle){(int)av_at_int(q, 0), (int)av_at_int(q, 1), (int)av_at_int(q, 2), (int)av_at_int(q, 3)};
    }
    for (int i = 0; i < count; i++) {
      if (i > 0) clear_rectangle(table, prefix_table, &rectangles[i - 1]);
      rectangle_sum(table, prefix_table, t, &rectangles[i]);
    }
  }
}

ALGOVIZ_TOPIC("searching/prefix-sums", run);
