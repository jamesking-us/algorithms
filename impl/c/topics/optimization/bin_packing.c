// Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
// fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
// on these small inputs.
#include <string.h>

#include "algoviz/topic.h"

static const char *const RULES[4] = {"next fit", "first fit", "best fit", "first fit decreasing"};

// The open bin the item goes into under the rule, or -1 to open a new bin. `space` is the room left in each.
static int choose_bin(const char *rule, const AvInts *space, int size) {
  if (strcmp(rule, "next fit") == 0) {
    const int last = space->len - 1;
    return last >= 0 && space->items[last] >= size ? last : -1;  // only the newest bin is still open
  }
  int choice = -1;
  for (int b = 0; b < space->len; b++) {
    if (space->items[b] >= size) {
      if (strcmp(rule, "best fit") != 0) return b;                           // first fit: the first bin with room
      if (choice == -1 || space->items[b] < space->items[choice]) choice = b;  // best fit: the least room that is still enough
    }
  }
  return choice;
}

// The positions of the items, largest first, ties in input order (insertion sort).
static int *largest_first(const int *sizes, int n) {
  int *order = AV_NEW(int, n);
  for (int i = 0; i < n; i++) order[i] = i;
  for (int i = 1; i < n; i++) {
    for (int k = i; k > 0 && sizes[order[k - 1]] < sizes[order[k]]; k--) {
      const int swap = order[k - 1];
      order[k - 1] = order[k];
      order[k] = swap;
    }
  }
  return order;
}

// The sizes in the order the rule takes them: first fit decreasing sorts them first.
static const int *in_order(const char *rule, const int *sizes, int n) {
  if (strcmp(rule, "first fit decreasing") != 0) return sizes;
  int *sorted = AV_NEW(int, n);
  const int *order = largest_first(sizes, n);
  for (int k = 0; k < n; k++) sorted[k] = sizes[order[k]];
  return sorted;
}

// The bins drawn on a plane: an outline per bin and a shaded box per item, with its label.
typedef struct {
  AvPlane *plane;
  int capacity;
  const char **labels;
  AvArray *items;
  int opened;
  AvStrs placed;
  AvInts points;
} View;

static void open_bin(View *view, int b) {
  const double c = view->capacity;
  av_plane_path(view->plane, av_format("bin %d", b + 1), ((double[]){b + 0.05, 0.0, b + 0.95, 0.0, b + 0.95, c, b + 0.05, c}),
                4, true, NULL);
  view->opened++;
}

static void place(View *view, int i, int b, int level, int size) {
  const char *name = view->labels[i];
  av_plane_filled_path(view->plane, name,
                       ((double[]){b + 0.15, level + 0.1, b + 0.85, level + 0.1, b + 0.85, level + size - 0.1, b + 0.15,
                                   level + size - 0.1}),
                       4, "visited");
  av_push(&view->points, av_plane_add_labelled(view->plane, b + 0.5, level + size / 2.0, av_format("%s %d", name, size), "dot"));
  av_push(&view->placed, name);
}

// Empty every bin before the next rule runs.
static void clear_bins(View *view) {
  av_plane_remove_all(view->plane, view->points.items, view->points.len);
  for (int k = 0; k < view->placed.len; k++) av_plane_path(view->plane, view->placed.items[k], NULL, 0, false, NULL);
  for (int b = 0; b < view->opened; b++) av_plane_path(view->plane, av_format("bin %d", b + 1), NULL, 0, false, NULL);
  view->points.len = 0;
  view->placed.len = 0;
  view->opened = 0;
}

// Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step.
static int pack(const char *rule, const int *sizes, int n, int capacity, View *view) {
  AvInts space = {0};
  for (int i = 0; i < n; i++) {
    if (view != NULL) av_array_pointer(view->items, "item", i);
    const int size = view == NULL ? sizes[i] : av_array_get(view->items, i);
    int b = choose_bin(rule, &space, size);
    if (b == -1) {
      av_push(&space, capacity);
      b = space.len - 1;
      if (view != NULL) open_bin(view, b);
    }
    if (view != NULL) place(view, i, b, capacity - space.items[b], size);
    space.items[b] -= size;
  }
  if (view != NULL) av_array_pointer(view->items, "item", -1);
  return space.len;
}

static void place_rest(const int *order, int n, int capacity, int i, AvInts *space, int *best) {
  if (space->len >= *best) return;
  if (i == n) {
    *best = space->len;
    return;
  }
  for (int b = 0; b < space->len; b++) {
    if (space->items[b] >= order[i]) {
      space->items[b] -= order[i];
      place_rest(order, n, capacity, i + 1, space, best);
      space->items[b] += order[i];
    }
  }
  av_push(space, capacity - order[i]);
  place_rest(order, n, capacity, i + 1, space, best);
  space->len--;
}

static int descending(const void *a, const void *b) {
  const int p = *(const int *)a;
  const int q = *(const int *)b;
  return (p < q) - (p > q);
}

// The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win.
static int fewest_bins(const int *sizes, int n, int capacity) {
  int *order = AV_NEW(int, n);
  memcpy(order, sizes, sizeof(int) * (size_t)n);
  av_sort(order, n, sizeof(int), descending);
  int best = n;
  AvInts space = {0};
  place_rest(order, n, capacity, 0, &space, &best);
  return best;
}

// Pack the items by each rule in turn, counting the bins each one used.
static void bin_packing(const int *sizes, int n, int capacity, AvTracer *t) {
  const char **labels = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) labels[i] = av_format("%c", (char)('a' + i));
  int widest = 0;
  for (int r = 0; r < 4; r++) {
    const int count = pack(RULES[r], in_order(RULES[r], sizes, n), n, capacity, NULL);
    if (count > widest) widest = count;
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(widest));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(capacity));
  av_json_put(spec, "x_label", av_str("bin"));
  av_json_put(spec, "y_label", av_str("space used"));
  AvPlane *plane = av_plane(t, "bins", spec);
  const char *rows[6] = {RULES[0], RULES[1], RULES[2], RULES[3], "lower bound", "optimum"};
  const char *columns[] = {"bins"};
  AvGrid *table = av_table(t, "bins used", rows, 6, columns, 1);
  int total = 0;
  for (int k = 0; k < n; k++) total += sizes[k];
  const int lower = (total + capacity - 1) / capacity;
  av_grid_set(table, 4, 0, lower);
  av_notef(t, "Total size %d, capacity %d: no packing can use fewer than %d bins", total, capacity, lower);
  View view = {plane, capacity, labels, NULL, 0, {0}, {0}};
  AvArray *items = av_labelled_array(t, "items", sizes, n, labels);
  view.items = items;
  int *sorted_sizes = AV_NEW(int, n);
  const char **sorted_labels = AV_NEW(const char *, n);
  const int *order = largest_first(sizes, n);
  for (int k = 0; k < n; k++) {
    sorted_sizes[k] = sizes[order[k]];
    sorted_labels[k] = labels[order[k]];
  }
  int used[4];
  for (int r = 0; r < 4; r++) {
    const char *rule = RULES[r];
    if (strcmp(rule, "first fit decreasing") == 0) {
      view.labels = sorted_labels;
      view.items = av_labelled_array(t, "items, largest first", sorted_sizes, n, sorted_labels);  // made when it starts
      av_note(t, "First fit decreasing: sort the items, largest first, then use first fit");
    }
    if (r != 0) clear_bins(&view);
    av_set(t, "rule", av_str(rule));
    int *current = AV_NEW(int, n);
    for (int i = 0; i < n; i++) current[i] = av_array_peek(view.items, i);
    const int count = pack(rule, current, n, capacity, &view);
    av_grid_set(table, r, 0, count);
    used[r] = count;
  }
  const int best = fewest_bins(sizes, n, capacity);
  av_grid_set(table, 5, 0, best);
  for (int row = 0; row < 4; row++) av_grid_mark(table, row, 0, used[row] == best ? "done" : "rejected");
  av_notef(t, "Trying every placement finds %d bins. Next fit used %d, first fit %d, best fit %d, first fit decreasing %d",
           best, used[0], used[1], used[2], used[3]);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Optimal");
  av_legend(t, "rejected", "More than optimal");
  const AvJson *items = av_get(input, "items");
  bin_packing(av_as_ints(items), av_len(items), (int)av_get_int(input, "capacity"), t);
}

ALGOVIZ_TOPIC("optimization/bin-packing", run);
