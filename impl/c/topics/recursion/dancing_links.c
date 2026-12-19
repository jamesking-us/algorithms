// Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//
// Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
// unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
// works because a removed node still remembers its neighbours.
#include "algoviz/topic.h"

// Finds every set of options (rows) that together contain each item (column) exactly once.
//
// Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
// The sizes table above the options shows how many options are still linked into each column.
typedef struct {
  AvGrid *options;
  AvGrid *sizes;
  AvTracer *t;
  const char *const *names;  // what each option is called
  AvInts left, right, up, down;
  AvInts column;  // the header of the node's column
  AvInts row;     // the option the node belongs to (-1 for the root and headers)
  int *size;      // how many options are still linked into each column
  AvInts chosen;  // the options picked so far
  AV_VEC(AvInts) solutions;
} DancingLinks;

// A new node in this column and option, linked only to itself in all four directions.
static int add_node(DancingLinks *d, int column, int row) {
  const int node = d->left.len;
  av_push(&d->left, node);
  av_push(&d->right, node);
  av_push(&d->up, node);
  av_push(&d->down, node);
  av_push(&d->column, column);
  av_push(&d->row, row);
  return node;
}

static DancingLinks *new_dancing_links(AvGrid *options, AvGrid *sizes, AvTracer *t, const char *const *names) {
  DancingLinks *d = AV_NEW(DancingLinks, 1);
  d->options = options;
  d->sizes = sizes;
  d->t = t;
  d->names = names;
  const int items = av_grid_cols(options);
  d->size = AV_NEW(int, items + 1);
  int *left = NULL;
  int *right = NULL;
  for (int c = 0; c <= items; c++) {
    // The root and the headers form one circular row; each header starts as an empty column.
    add_node(d, c, -1);
    left = d->left.items;
    right = d->right.items;
    left[c] = c > 0 ? c - 1 : items;
    right[c] = c < items ? c + 1 : 0;
  }
  for (int r = 0; r < av_grid_rows(options); r++) {
    int first = -1;  // the option's first node
    for (int item = 0; item < items; item++) {
      if (av_grid_value(options, r, item) == 0) continue;
      const int c = item + 1;
      const int node = add_node(d, c, r);
      left = d->left.items;
      right = d->right.items;
      int *up = d->up.items;
      int *down = d->down.items;
      if (first < 0) {
        first = node;
      } else {
        // Append the node at the end of its option's circular row ...
        left[node] = left[first];
        right[node] = first;
        right[left[first]] = node;
        left[first] = node;
      }
      // ... and at the bottom of its column.
      up[node] = up[c];
      down[node] = c;
      down[up[c]] = node;
      up[c] = node;
      d->size[c]++;
    }
  }
  for (int c = 1; c <= items; c++) {
    av_grid_set(sizes, 0, c - 1, d->size[c]);
  }
  return d;
}

// Take node j out of its column. It keeps its own up and down links.
static void unlink_node(DancingLinks *d, int j) {
  int *up = d->up.items;
  int *down = d->down.items;
  down[up[j]] = down[j];
  up[down[j]] = up[j];
  const int c = d->column.items[j];
  d->size[c]--;
  av_grid_mark(d->options, d->row.items[j], c - 1, "rejected");
  av_grid_set(d->sizes, 0, c - 1, d->size[c]);
}

// Put node j back where it was, using the links it kept.
static void relink_node(DancingLinks *d, int j) {
  int *up = d->up.items;
  int *down = d->down.items;
  const int c = d->column.items[j];
  d->size[c]++;
  av_grid_set(d->sizes, 0, c - 1, d->size[c]);
  av_grid_mark(d->options, d->row.items[j], c - 1, "idle");
  down[up[j]] = j;
  up[down[j]] = j;
}

// Remove column c from the header row, and every option that contains c from the other columns.
static void cover_column(DancingLinks *d, int c) {
  int *left = d->left.items;
  int *right = d->right.items;
  int *down = d->down.items;
  av_grid_mark(d->sizes, 0, c - 1, "rejected");
  right[left[c]] = right[c];
  left[right[c]] = left[c];
  for (int i = down[c]; i != c; i = down[i]) {
    av_grid_mark(d->options, d->row.items[i], c - 1, "rejected");
    for (int j = right[i]; j != i; j = right[j]) {
      unlink_node(d, j);
    }
  }
}

// Undo cover_column(c), visiting the nodes in exactly the opposite order.
static void uncover_column(DancingLinks *d, int c) {
  int *left = d->left.items;
  int *right = d->right.items;
  int *up = d->up.items;
  for (int i = up[c]; i != c; i = up[i]) {
    for (int j = left[i]; j != i; j = left[j]) {
      relink_node(d, j);
    }
    av_grid_mark(d->options, d->row.items[i], c - 1, "idle");
  }
  right[left[c]] = c;
  left[right[c]] = c;
  av_grid_mark(d->sizes, 0, c - 1, "idle");
}

// Mark every cell of the option that node r belongs to.
static void mark_option(DancingLinks *d, int r, const char *state) {
  int j = r;
  do {
    av_grid_mark(d->options, d->row.items[j], d->column.items[j] - 1, state);
    j = d->right.items[j];
  } while (j != r);
}

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return (x > y) - (x < y);
}

// Algorithm X: cover the item with the fewest options left, then try each of those options in turn.
static void search(DancingLinks *d) {
  AvTracer *t = d->t;
  const int *left = d->left.items;
  const int *right = d->right.items;
  const int *down = d->down.items;
  av_enter_with(t, "search", {"depth", av_int(d->chosen.len)});
  if (right[0] == 0) {
    // Every item is covered: the chosen options are an exact cover.
    AvInts cover = av_ints_copy(&d->chosen);
    av_sort(cover.items, cover.len, sizeof cover.items[0], compare_ints);
    av_push(&d->solutions, cover);
    av_set(t, "solutions", av_int(d->solutions.len));
    const char *names = "";
    for (int k = 0; k < cover.len; k++) {
      names = av_format("%s%s%s", names, k > 0 ? ", " : "", d->names[cover.items[k]]);
    }
    av_set(t, "cover", av_str(names));
    av_exit(t);
    return;
  }
  // Choose the column with the fewest options left: the leftmost of them on a tie.
  int best = 0;
  int fewest = 0;
  for (int c = right[0]; c != 0; c = right[c]) {
    const int count = av_grid_get(d->sizes, 0, c - 1);
    if (best == 0 || count < fewest) {
      best = c;
      fewest = count;
    }
  }
  if (fewest == 0) {
    // No option left contains this item, so nothing below here can cover it.
    av_grid_mark(d->sizes, 0, best - 1, "active");
    av_grid_mark(d->sizes, 0, best - 1, "idle");
    av_exit(t);
    return;
  }
  cover_column(d, best);
  for (int r = down[best]; r != best; r = down[r]) {
    av_push(&d->chosen, d->row.items[r]);
    mark_option(d, r, "path");
    for (int j = right[r]; j != r; j = right[j]) {
      cover_column(d, d->column.items[j]);
    }
    search(d);
    for (int j = left[r]; j != r; j = left[j]) {
      uncover_column(d, d->column.items[j]);
    }
    mark_option(d, r, "rejected");  // still out of play while column `best` is covered
    d->chosen.len--;
  }
  uncover_column(d, best);
  av_exit(t);
}

// Return every exact cover of the options table, each as a sorted list of row numbers.
static void exact_covers(AvTracer *t, AvGrid *options, AvGrid *sizes, const char *const *names) {
  DancingLinks *links = new_dancing_links(options, sizes, t, names);
  search(links);
  if (links->solutions.len == 0) {
    av_note(t, "Every branch ended at an item that no option left could cover: there is no exact cover");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *spec = av_get(input, "options");
  const AvJson *col_labels = av_get(spec, "col_labels");
  const char **items = av_as_strs(col_labels);
  const char **names = av_as_strs(av_get(spec, "row_labels"));
  const char *rows[] = {"size"};
  AvGrid *sizes = av_table(t, "sizes", rows, 1, items, av_len(col_labels));
  AvGrid *options = av_grid(t, "options", spec);
  av_legend(t, "path", "Chosen");
  av_legend(t, "rejected", "Covered");
  av_legend(t, "active", "No option left");
  exact_covers(t, options, sizes, names);
}

ALGOVIZ_TOPIC("recursion/dancing-links", run);
