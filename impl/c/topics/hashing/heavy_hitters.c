// Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
// the number of different items. Misra-Gries decrements every counter when a new item finds none
// free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
// more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
// of the same size is computed for comparison.
#include <stdint.h>

#include "algoviz/topic.h"

enum { ITEM = 0, COUNT = 1, OVER = 2 };  // the columns of the counter tables
static const int64_t PRIME = 2147483647;  // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
static const int64_t A[] = {742938285, 950706376};
static const int64_t B[] = {11, 23};

static const char **slot_names(int k) {
  const char **names = AV_NEW(const char *, k);
  for (int slot = 0; slot < k; slot++) names[slot] = av_format("%d", slot + 1);
  return names;
}

// k counters, each holding an item and a count that is never more than the item's true count.
typedef struct {
  AvTracer *t;
  AvGrid *table;
  int k;
  const char **items;  // "" is a free counter
  int *counts;
  int rounds;  // how often every counter was decremented: the most any count is too low
} MisraGries;

static MisraGries misra_gries_new(int k, AvTracer *t) {
  const char *columns[] = {"item", "count"};
  MisraGries mg = {t, av_table(t, "Misra-Gries", slot_names(k), k, columns, 2), k, AV_NEW(const char *, k),
                   AV_NEW(int, k), 0};
  for (int slot = 0; slot < k; slot++) mg.items[slot] = "";
  return mg;
}

static void misra_gries_add(MisraGries *mg, const char *item) {
  for (int slot = 0; slot < mg->k; slot++) {
    if (strcmp(mg->items[slot], item) == 0) {
      mg->counts[slot]++;
      av_grid_set(mg->table, slot, COUNT, mg->counts[slot]);
      return;
    }
  }
  for (int slot = 0; slot < mg->k; slot++) {
    if (mg->items[slot][0] == '\0') {
      mg->items[slot] = item;
      mg->counts[slot] = 1;
      av_grid_set_text(mg->table, slot, ITEM, item);
      av_grid_set(mg->table, slot, COUNT, 1);
      return;
    }
  }
  // No counter for it and none free: the item and one occurrence of every counted item cancel out.
  mg->rounds++;
  av_set(mg->t, "decrement rounds", av_int(mg->rounds));
  for (int slot = 0; slot < mg->k; slot++) {
    mg->counts[slot]--;
    if (mg->counts[slot] == 0) {
      mg->items[slot] = "";
      av_grid_clear(mg->table, slot, ITEM);
      av_grid_clear(mg->table, slot, COUNT);
    } else {
      av_grid_set(mg->table, slot, COUNT, mg->counts[slot]);
    }
  }
}

static int misra_gries_estimate(const MisraGries *mg, const char *item) {
  for (int slot = 0; slot < mg->k; slot++) {
    if (strcmp(mg->items[slot], item) == 0) return mg->counts[slot];
  }
  return 0;
}

// k counters that are never too low: a newcomer takes over the smallest counter and its count.
typedef struct {
  AvGrid *table;
  int k;
  const char **items;
  int *counts;
  int *over;  // how much of the count may belong to the items that held the counter before
} SpaceSaving;

static SpaceSaving space_saving_new(int k, AvTracer *t) {
  const char *columns[] = {"item", "count", "over"};
  SpaceSaving ss = {av_table(t, "Space-Saving", slot_names(k), k, columns, 3), k, AV_NEW(const char *, k),
                    AV_NEW(int, k), AV_NEW(int, k)};
  for (int slot = 0; slot < k; slot++) ss.items[slot] = "";
  return ss;
}

static void space_saving_add(SpaceSaving *ss, const char *item) {
  for (int slot = 0; slot < ss->k; slot++) {
    if (strcmp(ss->items[slot], item) == 0) {
      ss->counts[slot]++;
      av_grid_set(ss->table, slot, COUNT, ss->counts[slot]);
      return;
    }
  }
  for (int slot = 0; slot < ss->k; slot++) {
    if (ss->items[slot][0] == '\0') {
      ss->items[slot] = item;
      ss->counts[slot] = 1;
      av_grid_set_text(ss->table, slot, ITEM, item);
      av_grid_set(ss->table, slot, COUNT, 1);
      av_grid_set(ss->table, slot, OVER, 0);
      return;
    }
  }
  int smallest = 0;
  for (int slot = 1; slot < ss->k; slot++) {
    if (ss->counts[slot] < ss->counts[smallest]) smallest = slot;
  }
  // The newcomer may have been seen before, up to that many times, while it held no counter.
  ss->items[smallest] = item;
  ss->over[smallest] = ss->counts[smallest];
  ss->counts[smallest]++;
  av_grid_set_text(ss->table, smallest, ITEM, item);
  av_grid_set(ss->table, smallest, COUNT, ss->counts[smallest]);
  av_grid_set(ss->table, smallest, OVER, ss->over[smallest]);
}

// The item's count, or -1 if it holds no counter (it was seen at most the smallest count times).
static int space_saving_estimate(const SpaceSaving *ss, const char *item) {
  for (int slot = 0; slot < ss->k; slot++) {
    if (strcmp(ss->items[slot], item) == 0) return ss->counts[slot];
  }
  return -1;
}

static int64_t code_of(const char *word) {
  int64_t h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) h = (h * 31 + (unsigned char)*letter) & 0x7FFFFFFF;
  return h;
}

// A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts.
static int count_min(const char *const *stream, int n, int width, const char *item) {
  int best = n;
  for (int row = 0; row < 2; row++) {
    int64_t column = ((A[row] * code_of(item) + B[row]) % PRIME) % width;
    int counter = 0;
    for (int i = 0; i < n; i++) {
      if (((A[row] * code_of(stream[i]) + B[row]) % PRIME) % width == column) counter++;
    }
    if (counter < best) best = counter;
  }
  return best;
}

static const char *join(const AvStrs *parts) {
  const char *out = "";
  for (int i = 0; i < parts->len; i++) out = av_format("%s%s%s", out, i > 0 ? ", " : "", parts->items[i]);
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  int k = (int)av_get_int(input, "counters");
  const char **items = av_as_strs(av_get(input, "stream"));
  int n = av_len(av_get(input, "stream"));
  av_legend(t, "target", "Heavy");
  AvSymbolQueue *stream = av_symbol_queue(t, "stream");
  for (int i = 0; i < n; i++) av_symbol_queue_push(stream, items[i]);
  MisraGries misra_gries = misra_gries_new(k, t);
  SpaceSaving space_saving = space_saving_new(k, t);
  av_set(t, "threshold", av_str(av_format("more than %d/%d", n, k + 1)));
  while (!av_symbol_queue_empty(stream)) {
    const char *item = av_symbol_queue_pop(stream);
    misra_gries_add(&misra_gries, item);
    space_saving_add(&space_saving, item);
  }

  // Compare with the exact counts, which take a counter for every different item.
  AvStrs distinct = {0};
  for (int i = 0; i < n; i++) {
    if (!av_strs_contains(&distinct, items[i])) av_push(&distinct, items[i]);
  }
  const char *columns[] = {"exact", "Misra-Gries", "Space-Saving", "Count-Min"};
  AvGrid *compare = av_table(t, "counts", distinct.items, distinct.len, columns, 4);
  AvStrs heavy = {0};
  for (int row = 0; row < distinct.len; row++) {
    const char *item = distinct.items[row];
    int exact = 0;
    for (int i = 0; i < n; i++) {
      if (strcmp(items[i], item) == 0) exact++;
    }
    av_grid_set(compare, row, 0, exact);
    av_grid_set(compare, row, 1, misra_gries_estimate(&misra_gries, item));
    int saved = space_saving_estimate(&space_saving, item);
    if (saved >= 0) {
      av_grid_set(compare, row, 2, saved);
    } else {
      av_grid_set_text(compare, row, 2, "-");
    }
    av_grid_set(compare, row, 3, count_min(items, n, k, item));
    if (exact * (k + 1) > n) {
      av_grid_mark(compare, row, 0, "target");
      av_push(&heavy, av_format("%s (%d)", item, exact));
    }
  }
  const char *ratio = av_format("%d/%d", n, k + 1);
  if (heavy.len > 0) {
    av_notef(t, "Seen more than %s times, so certain to hold a Misra-Gries counter: %s", ratio, join(&heavy));
  } else {
    av_notef(t, "No item is seen more than %s times: the counters promise nothing", ratio);
  }
  av_notef(t, "Misra-Gries counts are at most %d too low; Space-Saving counts at most 'over' too high",
           misra_gries.rounds);
}

ALGOVIZ_TOPIC("hashing/heavy-hitters", run);
