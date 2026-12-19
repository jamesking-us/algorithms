// Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
// holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
// other item is kept, from a random first position, and the kept items move up a level with double
// the weight. The median or the 99th percentile is then read off the weighted items in order.
//
// Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
// bound on the rank error that holds for every stream; the random offsets make most errors cancel.
#include <stdlib.h>

#include "algoviz/topic.h"

typedef struct {
  int value;
  int point;  // the item's point on the plane
} Item;

typedef AV_VEC(Item) Items;

typedef struct {
  int value;
  int weight;
  int point;
} Weighted;

typedef AV_VEC(Weighted) WeightedItems;

// Levels of at most k items; an item at level h weighs 2^h. k is even.
typedef struct {
  int k;
  AvPlane *plane;
  AvPrng *prng;
  bool random_offsets;
  AvTracer *t;
  AV_VEC(Items) levels;
  int bound;  // the most any rank can be off by: the weight of every compaction so far
} Sketch;

static int size(const Sketch *sketch) {
  int count = 0;
  for (int h = 0; h < sketch->levels.len; h++) count += sketch->levels.items[h].len;
  return count;
}

// By value, ties by point: the same order in every language.
static int compare_items(const void *a, const void *b) {
  const Item *x = a;
  const Item *y = b;
  if (x->value != y->value) return x->value < y->value ? -1 : 1;
  return (x->point > y->point) - (x->point < y->point);
}

// Sort a full level, keep every other item from a random start and move those up a level.
static void compact(Sketch *sketch, int h) {
  Items items = {0};
  for (int i = 0; i < sketch->levels.items[h].len; i++) av_push(&items, sketch->levels.items[h].items[i]);
  av_sort(items.items, items.len, sizeof items.items[0], compare_items);
  int offset = sketch->random_offsets ? av_prng_next_int(sketch->prng, 2) : 0;
  Items kept = {0};
  AvInts dropped = {0};
  for (int i = offset; i < items.len; i += 2) av_push(&kept, items.items[i]);
  for (int i = 1 - offset; i < items.len; i += 2) av_push(&dropped, items.items[i].point);
  av_set(sketch->t, "compaction",
         av_str(av_format("level %d: keep positions %d, %d, %d, ...", h, offset, offset + 2, offset + 4)));
  av_plane_mark_all(sketch->plane, dropped.items, dropped.len, "rejected");
  av_plane_remove_all(sketch->plane, dropped.items, dropped.len);
  if (h + 1 == sketch->levels.len) av_push(&sketch->levels, (Items){0});
  for (int i = 0; i < kept.len; i++) av_plane_move(sketch->plane, kept.items[i].point, kept.items[i].value, (double)h + 1.0);
  sketch->levels.items[h].len = 0;
  for (int i = 0; i < kept.len; i++) av_push(&sketch->levels.items[h + 1], kept.items[i]);
  sketch->bound += 1 << h;
  av_set(sketch->t, "rank error bound", av_int(sketch->bound));
}

static void insert(Sketch *sketch, int value) {
  int point = av_plane_add(sketch->plane, value, 0.0);
  av_push(&sketch->levels.items[0], (Item){value, point});
  int h = 0;
  while (sketch->levels.items[h].len >= sketch->k) {
    compact(sketch, h);
    h++;
  }
}

// By value, ties by level (the lighter first), then point.
static int compare_weighted(const void *a, const void *b) {
  const Weighted *x = a;
  const Weighted *y = b;
  if (x->value != y->value) return x->value < y->value ? -1 : 1;
  if (x->weight != y->weight) return x->weight < y->weight ? -1 : 1;
  return (x->point > y->point) - (x->point < y->point);
}

// Every stored item as (value, weight, point), in order of value; ties by level, then point.
static WeightedItems weighted(const Sketch *sketch) {
  WeightedItems out = {0};
  for (int h = 0; h < sketch->levels.len; h++) {
    const Items *level = &sketch->levels.items[h];
    for (int i = 0; i < level->len; i++) av_push(&out, (Weighted){level->items[i].value, 1 << h, level->items[i].point});
  }
  av_sort(out.items, out.len, sizeof out.items[0], compare_weighted);
  return out;
}

// The estimated number of stream items at or below the value.
static int rank(const Sketch *sketch, int value) {
  int total = 0;
  WeightedItems items = weighted(sketch);
  for (int i = 0; i < items.len; i++) {
    if (items.items[i].value <= value) total += items.items[i].weight;
  }
  return total;
}

// The first stored item whose weighted rank reaches percent% of n.
static Weighted quantile(const Sketch *sketch, int percent, int n) {
  int total = 0;
  WeightedItems items = weighted(sketch);
  for (int i = 0; i < items.len; i++) {
    total += items.items[i].weight;
    if (total * 100 >= percent * n) return items.items[i];
  }
  av_fail("the weights add up to less than n");
}

// The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen.
static int top_level(int k, int n) {
  int h = 0;
  while (k * (1 << h) <= n) h++;
  return h;
}

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return (x > y) - (x < y);
}

static void run(const AvJson *input, AvTracer *t) {
  int k = (int)av_get_int(input, "k");
  const AvJson *stream = av_get(input, "stream");
  int n = av_len(stream);
  av_legend(t, "rejected", "Discarded");
  av_legend(t, "path", "Sketch answer");
  av_legend(t, "target", "Exact answer");
  int levels = top_level(k, n);
  double top = levels + 0.5;
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(1000));
  av_json_put(spec, "y_min", av_real(-0.5));
  av_json_put(spec, "y_max", av_real(top));
  av_json_put(spec, "x_label", av_str("value"));
  av_json_put(spec, "y_label", av_str("level"));
  AvPlane *plane = av_plane(t, "sketch", spec);
  const char *series[] = {"stream", "sketch"};
  const char *steps[] = {"sketch"};
  AvPlot *memory = av_plot_with(t, "memory", series, 2, "items seen", "items stored",
                                ((AvPlotOptions){.steps = steps, .step_count = 1}));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Sketch sketch = {k, plane, &prng, av_get_bool(input, "random_offsets"), t, {0}, 0};
  av_push(&sketch.levels, (Items){0});
  AvInts seen = {0};  // the whole stream, which the sketch exists to avoid keeping: for comparison only
  for (int i = 0; i < n; i++) {
    int value = (int)av_at_int(stream, i);
    insert(&sketch, value);
    av_push(&seen, value);
    int count = seen.len;
    av_plot_add(memory, "stream", count, count);
    av_plot_add(memory, "sketch", count, size(&sketch));
  }

  AvInts ordered = av_ints_copy(&seen);
  av_sort(ordered.items, ordered.len, sizeof ordered.items[0], compare_ints);
  const AvJson *queries = av_get(input, "queries");
  for (int q = 0; q < av_len(queries); q++) {
    int percent = (int)av_at_int(queries, q);
    Weighted answer = quantile(&sketch, percent, n);
    int value = answer.value;
    int exact = ordered.items[(percent * n + 99) / 100 - 1];
    double left = value;
    double right = exact;
    av_plane_path(plane, "sketch answer", ((double[]){left, -0.5, left, top}), 2, false, "path");
    av_plane_path(plane, "exact answer", ((double[]){right, -0.5, right, top}), 2, false, "target");
    av_plane_probe(plane, answer.point);
    int estimated = rank(&sketch, value);
    int true_rank = 0;
    for (int i = 0; i < seen.len; i++) {
      if (seen.items[i] <= value) true_rank++;
    }
    av_notef(t, "p%d: the sketch says %d, exactly it is %d. Rank of %d: %d in the sketch, %d in the stream, off by %d (bound %d)",
             percent, value, exact, value, estimated, true_rank, abs(estimated - true_rank), sketch.bound);
  }
  av_notef(t, "%d items seen, %d stored", n, size(&sketch));
}

ALGOVIZ_TOPIC("hashing/streaming-quantiles", run);
