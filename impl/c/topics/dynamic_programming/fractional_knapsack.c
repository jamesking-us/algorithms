// Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.
#include "algoviz/topic.h"

enum { WEIGHT = 0, VALUE = 1, TAKEN = 2 };  // the columns of the table

// What was packed: the weight taken of each item, and the value of it all.
typedef struct {
  int *taken;
  double total;
} Packed;

// Items are named A, B, C, ... in input order.
static const char *name(int k) { return av_format("%c", (char)('A' + k)); }

typedef struct {
  int index;
  long long weight;
  long long value;
} Item;

// Best value per unit of weight first; equal ratios stay in input order (av_sort is stable).
static int by_ratio(const void *a, const void *b) {
  const Item *x = a;
  const Item *y = b;
  // x.value / x.weight > y.value / y.weight. Multiplying both sides by the two weights
  // compares the same thing with nothing rounded.
  long long left = x->value * y->weight;
  long long right = y->value * x->weight;
  return (left < right) - (left > right);
}

// Return the weight taken of each item, and the value of what was taken. Weights are positive.
static Packed fractional_knapsack(const int *weights, const int *values, int n, int capacity, AvTracer *t) {
  Item *items = AV_NEW(Item, n);
  for (int k = 0; k < n; k++) items[k] = (Item){k, weights[k], values[k]};
  av_sort(items, n, sizeof items[0], by_ratio);
  int *order = AV_NEW(int, n);
  const char **names = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    order[k] = items[k].index;
    names[k] = name(order[k]);
  }
  AvGrid *table = av_table(t, "items", names, n, ((const char *[]){"w", "v", "take"}), 3);
  for (int row = 0; row < n; row++) {
    av_grid_set(table, row, WEIGHT, weights[order[row]]);
    av_grid_set(table, row, VALUE, values[order[row]]);
  }

  int *taken = AV_NEW(int, n);
  double total = 0.0;
  int room = capacity;
  av_set(t, "room", av_int(room));
  for (int row = 0; row < n; row++) {
    const int k = order[row];
    const int weight = av_grid_get(table, row, WEIGHT);
    const int take = weight < room ? weight : room;
    taken[k] = take;
    av_grid_set(table, row, TAKEN, take);
    if (take == 0) {
      av_grid_mark(table, row, TAKEN, "rejected");  // the knapsack is already full
      continue;
    }
    av_grid_mark(table, row, TAKEN, "path");
    if (take < weight) {
      av_notef(t, "Item %s does not fit whole: take %d of its %d, and the same share of its value", name(k), take,
               weight);
    }
    total += (double)values[k] * take / weight;
    room -= take;
    av_set(t, "room", av_int(room));
    av_set(t, "total value", av_real(total));
  }
  return (Packed){taken, total};
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *weights = av_get(input, "weights");
  fractional_knapsack(av_as_ints(weights), av_as_ints(av_get(input, "values")), av_len(weights),
                      (int)av_get_int(input, "capacity"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/fractional-knapsack", run);
