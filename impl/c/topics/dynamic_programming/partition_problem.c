// Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.
#include "algoviz/topic.h"

// Put every value in `first` or `second` so that both add up to the same. Return false if that cannot be done.
static bool partition(AvArray *values, AvList *first, AvList *second, AvTracer *t) {
  const int n = av_array_size(values);
  int total = 0;
  for (int i = 0; i < n; i++) {
    total += av_array_get(values, i);
  }
  av_set(t, "total", av_int(total));
  if (av_mod(total, 2) == 1) {
    av_notef(t, "The total %d is odd: no two groups of whole numbers can have equal sums", total);
    return false;
  }
  const int half = (int)av_floordiv(total, 2);
  av_set(t, "half", av_int(half));

  // reach[i][s] is 1 if some of the first i values add up to exactly s.
  const char **row_labels = AV_NEW(const char *, n + 1);
  const char **col_labels = AV_NEW(const char *, half + 1);
  row_labels[0] = "none";
  for (int i = 0; i < n; i++) row_labels[i + 1] = av_format("%d", av_array_peek(values, i));
  for (int s = 0; s <= half; s++) col_labels[s] = av_format("%d", s);
  AvGrid *reach = av_table(t, "reach", row_labels, n + 1, col_labels, half + 1);
  av_grid_set(reach, 0, 0, 1);  // no values add up to 0
  for (int s = 1; s <= half; s++) {
    av_grid_set(reach, 0, s, 0);
  }
  for (int i = 1; i <= n; i++) {
    const int value = av_array_peek(values, i - 1);
    av_array_pointer(values, "i", i - 1);
    for (int s = 0; s <= half; s++) {
      int reachable = av_grid_get(reach, i - 1, s);  // leave the value out
      if (reachable == 0 && value <= s) {
        reachable = av_grid_get(reach, i - 1, s - value);  // put the value in
      }
      av_grid_set(reach, i, s, reachable);
    }
  }
  av_array_pointer(values, "i", -1);

  if (av_grid_value(reach, n, half) == 0) {
    av_notef(t, "No group of the values adds up to %d", half);
    return false;
  }

  // Walk back from the corner. Where the cell above also holds 1, the value was not needed.
  int s = half;
  for (int i = n; i > 0; i--) {
    if (av_grid_value(reach, i - 1, s) == 1) {
      av_grid_mark(reach, i, s, "visited");
      av_array_mark(values, i - 1, "visited");
      av_list_append(second, av_array_peek(values, i - 1));
    } else {
      av_grid_mark(reach, i, s, "path");
      av_array_mark(values, i - 1, "path");
      av_list_append(first, av_array_peek(values, i - 1));
      s -= av_array_peek(values, i - 1);
    }
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *values = av_array_json(t, "values", av_get(input, "values"));
  AvList *first = av_list(t, "first group", NULL);
  AvList *second = av_list(t, "second group", NULL);
  partition(values, first, second, t);
}

ALGOVIZ_TOPIC("dynamic-programming/partition-problem", run);
