// Counting sort: sort small non-negative integers without comparing them.
#include "algoviz/topic.h"

// Sort a, whose values must all be integers in 0..k.
static void counting_sort(AvArray *a, AvTracer *t, int k) {
  int n = av_array_size(a);
  AvArray *count = av_array(t, "count", AV_NEW(int, k + 1), k + 1);
  AvArray *output = av_array(t, "output", AV_NEW(int, n), n);

  av_note(t, "Count how many times each value occurs");
  for (int i = 0; i < n; i++) {
    int v = av_array_get(a, i);
    int c = av_array_get(count, v);
    av_array_set(count, v, c + 1);
  }

  av_note(t, "Turn each count into the position where that value's block starts");
  int start = 0;
  for (int v = 0; v <= k; v++) {
    int occurrences = av_array_get(count, v);
    av_array_set(count, v, start);
    start += occurrences;
  }

  av_note(t, "Place each value at the next free position of its block");
  for (int i = 0; i < n; i++) {
    int v = av_array_get(a, i);
    int position = av_array_get(count, v);
    av_array_set(output, position, v);
    av_array_mark(output, position, "done");
    av_array_set(count, v, position + 1);
  }

  av_note(t, "Copy the sorted values back");
  for (int i = 0; i < n; i++) {
    int v = av_array_get(output, i);
    av_array_set(a, i, v);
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
  counting_sort(a, t, largest);
}

ALGOVIZ_TOPIC("sorting/counting-sort", run);
