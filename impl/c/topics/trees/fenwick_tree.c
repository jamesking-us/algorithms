// A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.
#include "algoviz/topic.h"

// i written in binary, with leading zeros up to `digits` digits.
static const char *binary(int i, int digits) {
  char *text = AV_NEW(char, digits + 1);
  for (int bit = digits - 1; bit >= 0; --bit) {
    text[digits - 1 - bit] = ((i >> bit) & 1) != 0 ? '1' : '0';
  }
  return text;
}

// Prefix sums over values[1..n], with point updates. Index 0 is not used.
//
// tree[i] holds the sum of a block of values that ends at i. The block is as long as the
// lowest set bit of i is worth, `i & -i`: tree[6] covers values[5..6], tree[8] covers values[1..8].
typedef struct {
  AvTracer *t;
  int n;
  int digits;
  AvArray *values;
  AvArray *tree;
  AvInts marked;  // tree cells the last operation marked
  bool query_shown;
} FenwickTree;

// The number of binary digits needed to write any index up to n.
static int digits_for(int n) {
  int digits = 1;
  while ((1 << digits) <= n) {
    ++digits;
  }
  return digits;
}

// Show i in binary and the block of values that tree[i] covers.
static void show_block(FenwickTree *ft, int i) {
  int low = i & -i;
  av_set(ft->t, "i", av_str(av_format("%d (binary %s), lowest set bit %d", i, binary(i, ft->digits), low)));
  av_array_range(ft->values, "block", i - low + 1, i);
}

static void mark(FenwickTree *ft, int i, const char *state) {
  av_array_mark(ft->tree, i, state);
  av_push(&ft->marked, i);
}

// Remove the marks the previous operation left on the tree.
static void clear_marks(FenwickTree *ft) {
  for (int k = 0; k < ft->marked.len; k++) {
    av_array_mark(ft->tree, ft->marked.items[k], "idle");
  }
  ft->marked.len = 0;
}

// Start every cell with its own value, then add each finished cell into the next cell that covers it.
static void build(FenwickTree *ft) {
  av_note(ft->t, "Build: every cell starts with its own value");
  for (int i = 1; i <= ft->n; ++i) {
    av_array_set(ft->tree, i, av_array_get(ft->values, i));
  }
  av_note(ft->t, "Then each cell, in order, is added into the next longer block that contains it");
  for (int i = 1; i <= ft->n; ++i) {
    show_block(ft, i);
    int parent = i + (i & -i);
    if (parent <= ft->n) {
      int block_sum = av_array_get(ft->tree, i);
      av_array_set(ft->tree, parent, av_array_get(ft->tree, parent) + block_sum);
    }
  }
}

static FenwickTree fenwick_tree_new(AvTracer *t, const int *values, int n) {
  FenwickTree ft = {t, n, digits_for(n), NULL, NULL, {0}, false};
  // The values moved up one place, so that the first one is at index 1.
  int *shifted = AV_NEW(int, n + 1);
  for (int i = 0; i < n; i++) shifted[i + 1] = values[i];
  ft.values = av_array(t, "values", shifted, n + 1);
  ft.tree = av_array(t, "tree", AV_NEW(int, n + 1), n + 1);
  av_array_mark(ft.values, 0, "rejected");
  av_array_mark(ft.tree, 0, "rejected");
  build(&ft);
  return ft;
}

// Add up the blocks that tile values[1..i], from the one ending at i back to the start.
static int prefix(FenwickTree *ft, int i, const char *state) {
  int total = 0;
  while (i > 0) {
    show_block(ft, i);
    total += av_array_get(ft->tree, i);
    mark(ft, i, state);
    i -= i & -i;  // drop the lowest set bit: the block that ends where this one begins
  }
  return total;
}

// The sum of values[1..i].
static int prefix_sum(FenwickTree *ft, int i) {
  clear_marks(ft);
  av_array_range(ft->values, "query", 1, i);
  ft->query_shown = true;
  int total = prefix(ft, i, "path");
  av_set(ft->t, "sum", av_int(total));
  return total;
}

// The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1.
static int range_sum(FenwickTree *ft, int lo, int hi) {
  clear_marks(ft);
  av_array_range(ft->values, "query", lo, hi);
  ft->query_shown = true;
  int upper = prefix(ft, hi, "path");
  int lower = prefix(ft, lo - 1, "rejected");
  av_set(ft->t, "sum", av_str(av_format("%d - %d = %d", upper, lower, upper - lower)));
  return upper - lower;
}

// Add delta to values[i], and to every tree cell whose block contains i.
static void add(FenwickTree *ft, int i, int delta) {
  clear_marks(ft);
  if (ft->query_shown) {
    av_array_range(ft->values, "query", 0, -1);
    ft->query_shown = false;
  }
  av_array_set(ft->values, i, av_array_get(ft->values, i) + delta);
  while (i <= ft->n) {
    show_block(ft, i);
    av_array_set(ft->tree, i, av_array_get(ft->tree, i) + delta);
    mark(ft, i, "active");
    i += i & -i;  // add the lowest set bit: the next longer block that contains this one
  }
}

static void apply(FenwickTree *ft, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  if (strcmp(name, "prefix_sum") == 0) {
    prefix_sum(ft, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "range_sum") == 0) {
    range_sum(ft, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  } else if (strcmp(name, "add") == 0) {
    add(ft, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  FenwickTree ft = fenwick_tree_new(t, av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&ft, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/fenwick-tree", run);
