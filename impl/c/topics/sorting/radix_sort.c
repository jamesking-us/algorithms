// LSD radix sort in base 10: a stable counting sort on each digit, least significant first.
#include "algoviz/topic.h"

enum { BASE = 10 };

// Reorder a by one decimal digit, keeping values with the same digit in their current order.
static void sort_by_digit(AvArray *a, AvArray *count, AvArray *output, int place) {
  int n = av_array_size(a);
  for (int i = 0; i < n; i++) {  // count how many values have each digit
    int d = av_array_get(a, i) / place % BASE;
    int c = av_array_get(count, d);
    av_array_set(count, d, c + 1);
  }
  int start = 0;
  for (int d = 0; d < BASE; d++) {  // turn each count into the position where that digit's block starts
    int occurrences = av_array_get(count, d);
    av_array_set(count, d, start);
    start += occurrences;
  }
  for (int i = 0; i < n; i++) {  // place each value at the next free position of its digit's block
    int v = av_array_get(a, i);
    int d = v / place % BASE;
    int position = av_array_get(count, d);
    av_array_set(output, position, v);
    av_array_mark(output, position, "visited");
    av_array_set(count, d, position + 1);
  }
  for (int i = 0; i < n; i++) {  // copy back
    int v = av_array_get(output, i);
    av_array_set(a, i, v);
    av_array_mark(output, i, "idle");
  }
  for (int d = 0; d < BASE; d++) {  // clear the counts for the next digit
    av_array_set(count, d, 0);
  }
}

// Sort a, whose values must all be integers in 0..largest.
static void radix_sort(AvArray *a, AvTracer *t, int largest) {
  AvArray *count = av_array(t, "count", AV_NEW(int, BASE), BASE);
  AvArray *output = av_array(t, "output", AV_NEW(int, av_array_size(a)), av_array_size(a));
  long long place = 1;  // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
  while (place <= largest) {
    av_set(t, "place", av_int(place));
    sort_by_digit(a, count, output, (int)place);
    place *= BASE;
  }
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  int largest = 0;
  for (int i = 0; i < av_len(values); i++) {
    int v = (int)av_at_int(values, i);
    if (i == 0 || v > largest) {
      largest = v;
    }
  }
  AvArray *a = av_array_json(t, "a", values);
  radix_sort(a, t, largest);
}

ALGOVIZ_TOPIC("sorting/radix-sort", run);
