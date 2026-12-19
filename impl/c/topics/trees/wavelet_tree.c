// A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).
#include "algoviz/topic.h"

typedef struct {
  int a;
  int b;
} Pair;

typedef AV_VEC(Pair) Pairs;

// 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
static const char *ordinal(int k) {
  if (k % 100 >= 11 && k % 100 <= 13) return av_format("%dth", k);
  switch (k % 10) {
    case 1:
      return av_format("%dst", k);
    case 2:
      return av_format("%dnd", k);
    case 3:
      return av_format("%drd", k);
    default:
      return av_format("%dth", k);
  }
}

static const char **row_labels(int levels) {
  const char **rows = AV_NEW(const char *, 3 * levels + 1);
  for (int d = 0; d < levels; ++d) {
    rows[3 * d] = av_format("level %d", d);
    rows[3 * d + 1] = av_format("bits %d", d);
    rows[3 * d + 2] = av_format("ones %d", d);
  }
  rows[3 * levels] = av_format("level %d", levels);
  return rows;
}

static const char **column_labels(int n) {
  const char **cols = AV_NEW(const char *, n + 1);
  for (int i = 0; i <= n; ++i) cols[i] = av_format("%d", i);
  return cols;
}

// A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
//
// Level 0 is the sequence. A node splits its values by one bit, the most significant first:
// bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
// level by level, every node is a contiguous stretch of its level, with the left child's
// values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones
// in "bits d" before each position, so that the ones in any stretch take two reads.
typedef struct {
  AvTracer *t;
  int n;
  int levels;
  AvGrid *table;
  Pairs marked;  // cells the last query marked: (row, column)
} WaveletTree;

static int levels_for(int sigma) {
  int levels = 0;
  while ((1 << levels) < sigma) ++levels;
  return levels;
}

static int level(int d) { return 3 * d; }
static int bits(int d) { return 3 * d + 1; }
static int ones(int d) { return 3 * d + 2; }

static void build(WaveletTree *tree, const int *values) {
  AvGrid *table = tree->table;
  av_note(tree->t, "Level 0 is the sequence itself");
  for (int i = 0; i < tree->n; ++i) {
    av_grid_set(table, level(0), i, values[i]);
  }
  Pairs nodes = {0};
  av_push(&nodes, (Pair){0, tree->n});
  for (int d = 0; d < tree->levels; ++d) {
    int shift = tree->levels - 1 - d;
    av_notef(tree->t, "Level %d: bit %d of each value; 0 goes left, 1 goes right", d, shift);
    av_grid_set(table, ones(d), 0, 0);
    int count = 0;
    for (int i = 0; i < tree->n; ++i) {
      int value = av_grid_get(table, level(d), i);
      int bit = (value >> shift) & 1;
      av_grid_set(table, bits(d), i, bit);
      count += bit;
      av_grid_set(table, ones(d), i + 1, count);
    }
    // Each node passes its 0s, then its 1s, to the next level, each group in its order.
    Pairs children = {0};
    for (int k = 0; k < nodes.len; k++) {
      int start = nodes.items[k].a;
      int end = nodes.items[k].b;
      int at = start;
      for (int want = 0; want <= 1; ++want) {
        int first = at;
        for (int i = start; i < end; ++i) {
          if (av_grid_value(table, bits(d), i) == want) {
            av_grid_set(table, level(d + 1), at, av_grid_value(table, level(d), i));
            ++at;
          }
        }
        av_push(&children, (Pair){first, at});
      }
    }
    nodes = children;
  }
  av_notef(tree->t, "Level %d holds the values in sorted order", tree->levels);
}

static WaveletTree wavelet_tree_new(AvTracer *t, int sigma, const int *values, int n) {
  WaveletTree tree = {t, n, levels_for(sigma), NULL, {0}};
  tree.table = av_table(t, "levels", row_labels(tree.levels), 3 * tree.levels + 1, column_labels(n), n + 1);
  build(&tree, values);
  return tree;
}

// Mark positions l..r-1 of level d: where the query's values are at this level.
static void mark_range(WaveletTree *tree, int d, int l, int r, const char *state) {
  for (int i = l; i < r; ++i) {
    av_grid_mark(tree->table, level(d), i, state);
    av_push(&tree->marked, (Pair){level(d), i});
  }
}

static void clear_marks(WaveletTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_grid_mark(tree->table, tree->marked.items[k].a, tree->marked.items[k].b, "idle");
  }
  tree->marked.len = 0;
}

// The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros.
static int kth_smallest(WaveletTree *tree, int lo, int hi, int k) {
  clear_marks(tree);
  av_notef(tree->t, "The %s smallest of positions %d to %d", ordinal(k), lo, hi);
  int l = lo;
  int r = hi + 1;  // the range, as positions start <= l <= r <= end in the current node
  int start = 0;
  int end = tree->n;
  int value = 0;
  for (int d = 0; d < tree->levels; ++d) {
    mark_range(tree, d, l, r, "active");
    int ones_start = av_grid_get(tree->table, ones(d), start);
    int ones_l = av_grid_get(tree->table, ones(d), l);
    int ones_r = av_grid_get(tree->table, ones(d), r);
    int ones_end = av_grid_get(tree->table, ones(d), end);
    int zeros_here = (r - l) - (ones_r - ones_l);
    int zeros_node = (end - start) - (ones_end - ones_start);
    const char *level_text = av_format("Level %d: %d of the range have bit 0, and k = %d", d, zeros_here, k);
    if (k <= zeros_here) {
      av_notef(tree->t, "%s ≤ %d: go left", level_text, zeros_here);
      l = start + (l - start) - (ones_l - ones_start);  // zeros before l in the node
      r = l + zeros_here;
      end = start + zeros_node;
    } else {
      av_notef(tree->t, "%s > %d: skip them and go right", level_text, zeros_here);
      k -= zeros_here;  // the zeros are all smaller
      l = start + zeros_node + (ones_l - ones_start);  // ones before l in the node
      r = l + (ones_r - ones_l);
      start += zeros_node;
      value |= 1 << (tree->levels - 1 - d);
    }
    av_set(tree->t, "k", av_int(k));
  }
  mark_range(tree, tree->levels, l, r, "path");
  av_set(tree->t, "answer", av_int(value));
  return value;
}

// How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches.
static int rank(WaveletTree *tree, int c, int lo, int hi) {
  clear_marks(tree);
  av_notef(tree->t, "How many %ds in positions %d to %d", c, lo, hi);
  int l = lo;
  int r = hi + 1;
  int start = 0;
  int end = tree->n;
  for (int d = 0; d < tree->levels; ++d) {
    mark_range(tree, d, l, r, "active");
    int bit = (c >> (tree->levels - 1 - d)) & 1;
    int ones_start = av_grid_get(tree->table, ones(d), start);
    int ones_l = av_grid_get(tree->table, ones(d), l);
    int ones_r = av_grid_get(tree->table, ones(d), r);
    int ones_end = av_grid_get(tree->table, ones(d), end);
    int zeros_node = (end - start) - (ones_end - ones_start);
    av_notef(tree->t, "Bit %d of %d is %d: keep the part of the range with bit %d", tree->levels - 1 - d, c, bit, bit);
    if (bit == 0) {
      l = start + (l - start) - (ones_l - ones_start);
      r = start + (r - start) - (ones_r - ones_start);
      end = start + zeros_node;
    } else {
      l = start + zeros_node + (ones_l - ones_start);
      r = start + zeros_node + (ones_r - ones_start);
      start += zeros_node;
    }
    av_set(tree->t, "count", av_int(r - l));
  }
  mark_range(tree, tree->levels, l, r, "path");
  av_set(tree->t, "answer", av_int(r - l));
  return r - l;
}

static void apply(WaveletTree *tree, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  if (strcmp(name, "kth_smallest") == 0) {
    kth_smallest(tree, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2), (int)av_at_int(operation, 3));
  } else if (strcmp(name, "rank") == 0) {
    rank(tree, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2), (int)av_at_int(operation, 3));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  WaveletTree tree = wavelet_tree_new(t, (int)av_get_int(input, "sigma"), av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&tree, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/wavelet-tree", run);
