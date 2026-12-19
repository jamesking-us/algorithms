// Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.
#include "algoviz/topic.h"

static void pigeonhole_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  if (n == 0) {
    return;
  }
  av_note(t, "Find the smallest and largest values: the range decides how many holes there are");
  int smallest = av_array_get(a, 0);
  int largest = smallest;
  for (int i = 1; i < n; i++) {
    int v = av_array_get(a, i);
    smallest = v < smallest ? v : smallest;
    largest = v > largest ? v : largest;
  }
  av_set(t, "min", av_int(smallest));
  av_set(t, "max", av_int(largest));
  // Hole h is for the value smallest + h, and is headed by that value.
  int count = largest - smallest + 1;
  const char **values = AV_NEW(const char *, count);
  for (int h = 0; h < count; h++) {
    values[h] = av_format("%d", smallest + h);
  }
  AvBuckets *holes = av_labelled_buckets(t, "holes", count, values);

  av_note(t, "Drop each value into its hole");
  for (int i = 0; i < n; i++) {
    int v = av_array_get(a, i);
    int h = v - smallest;
    av_set(t, "hole", av_int(h));
    av_buckets_put(holes, h, v);
  }
  av_set(t, "hole", av_null());

  av_note(t, "Visit the holes in order and take the values out, first in first out");
  int k = 0;
  for (int h = 0; h < av_buckets_count(holes); h++) {
    av_buckets_probe(holes, h);
    while (av_buckets_size(holes, h) > 0) {
      int v = av_buckets_peek_key(holes, h, 0);
      av_buckets_remove(holes, h, 0);
      av_array_set(a, k, v);
      av_array_mark(a, k, "done");
      k++;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  pigeonhole_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/pigeonhole-sort", run);
