// Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.
#include "algoviz/topic.h"

// Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
static void insertion_sort(AvArray *a, int lo, int hi) {
  for (int i = lo + 1; i <= hi; i++) {
    int j = i;
    while (j > lo && av_array_less(a, j, j - 1)) {
      av_array_swap(a, j, j - 1);
      j--;
    }
  }
}

// Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width.
static void bucket_sort(AvArray *a, AvTracer *t, int count, int limit) {
  int n = av_array_size(a);
  AvBuckets *buckets = av_buckets(t, "buckets", count);

  av_note(t, "Scatter: each value goes into the bucket that covers its part of the range");
  for (int i = 0; i < n; i++) {
    int v = av_array_get(a, i);
    int b = (int)((long long)v * count / limit);
    av_set(t, "bucket", av_str(av_format("floor(%d * %d / %d) = %d", v, count, limit, b)));
    av_buckets_put(buckets, b, v);
  }

  av_note(t, "Gather: empty the buckets in order into the array, and sort each one's stretch by insertion");
  int start = 0;  // where the current bucket's values begin in the array
  for (int b = 0; b < count; b++) {
    int size = av_buckets_size(buckets, b);
    if (size == 0) {
      continue;
    }
    int end = start + size - 1;
    av_array_range(a, "bucket", start, end);
    for (int i = start; i <= end; i++) {
      int v = av_buckets_peek_key(buckets, b, 0);
      av_buckets_remove(buckets, b, 0);
      av_array_set(a, i, v);
    }
    insertion_sort(a, start, end);
    for (int i = start; i <= end; i++) {
      av_array_mark(a, i, "done");
    }
    start = end + 1;
  }
  if (n > 0) {
    av_array_range(a, "bucket", 0, -1);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  bucket_sort(a, t, (int)av_get_int(input, "buckets"), (int)av_get_int(input, "limit"));
}

ALGOVIZ_TOPIC("sorting/bucket-sort", run);
