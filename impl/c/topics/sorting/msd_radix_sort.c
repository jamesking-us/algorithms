// MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit.
#include "algoviz/topic.h"

enum { BASE = 10 };

// Sort a[lo..hi], whose values agree on every digit above `place`.
static void sort(AvArray *a, AvArray *count, AvArray *aux, AvTracer *t, int lo, int hi, int place) {
  if (lo > hi) {
    return;
  }
  av_array_range(a, "group", lo, hi);
  if (lo == hi || place == 0) {  // one value, or no digits left to tell them apart
    for (int i = lo; i <= hi; i++) {
      av_array_mark(a, i, "done");
    }
    return;
  }
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)}, {"place", av_int(place)});
  for (int i = lo; i <= hi; i++) {  // count how many values have each digit
    int d = av_array_get(a, i) / place % BASE;
    int seen = av_array_get(count, d);
    av_array_set(count, d, seen + 1);
  }
  int start[BASE + 1] = {0};      // where each digit's block starts, counted from lo; start[BASE] is the end
  for (int d = 0; d < BASE; d++) {  // turn each count into the position where that digit's block starts
    int occurrences = av_array_get(count, d);
    if (occurrences > 0) {
      av_array_set(count, d, start[d]);
    }
    start[d + 1] = start[d] + occurrences;
  }
  for (int i = lo; i <= hi; i++) {  // place each value at the next free position of its digit's block
    int v = av_array_get(a, i);
    int d = v / place % BASE;
    int position = av_array_get(count, d);
    av_array_set(aux, lo + position, v);
    av_array_set(count, d, position + 1);
  }
  for (int i = lo; i <= hi; i++) {  // copy back
    int v = av_array_get(aux, i);
    av_array_set(a, i, v);
  }
  for (int d = 0; d < BASE; d++) {  // clear the counts for the next call
    if (start[d + 1] > start[d]) {
      av_array_set(count, d, 0);
    }
  }
  for (int d = 0; d < BASE; d++) {  // each block agrees on one more digit: sort it by the next one
    sort(a, count, aux, t, lo + start[d], lo + start[d + 1] - 1, place / BASE);
  }
  av_exit(t);
}

// Sort a, whose values are integers in 0..largest. Shorter values have leading zeros.
static void msd_radix_sort(AvArray *a, AvTracer *t, int largest) {
  AvArray *count = av_array(t, "count", AV_NEW(int, BASE), BASE);
  AvArray *aux = av_array(t, "aux", AV_NEW(int, av_array_size(a)), av_array_size(a));
  int place = 1;  // the place value of the leading digit of the largest value
  while (place <= largest / BASE) {
    place *= BASE;
  }
  sort(a, count, aux, t, 0, av_array_size(a) - 1, place);
  av_array_range(a, "group", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  const int *values = av_array_values(a);
  int largest = 0;
  for (int i = 0; i < av_array_size(a); i++) {
    if (i == 0 || values[i] > largest) {
      largest = values[i];
    }
  }
  msd_radix_sort(a, t, largest);
}

ALGOVIZ_TOPIC("sorting/msd-radix-sort", run);
