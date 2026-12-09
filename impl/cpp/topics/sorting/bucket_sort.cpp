// Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
void insertion_sort(TracedArray& a, int lo, int hi) {
  for (int i = lo + 1; i <= hi; ++i) {
    int j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j, j - 1);
      --j;
    }
  }
}

// Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width.
void bucket_sort(TracedArray& a, Tracer& t, int count, int limit) {
  int n = a.size();
  TracedBuckets buckets = t.buckets("buckets", count);

  t.note("Scatter: each value goes into the bucket that covers its part of the range");
  for (int i = 0; i < n; ++i) {
    int v = a.get(i);
    int b = v * count / limit;
    t.set("bucket", "floor(" + std::to_string(v) + " * " + std::to_string(count) + " / " + std::to_string(limit) +
                        ") = " + std::to_string(b));
    buckets.put(b, v);
  }

  t.note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion");
  int start = 0;  // where the current bucket's values begin in the array
  for (int b = 0; b < count; ++b) {
    int size = buckets.size(b);
    if (size == 0) {
      continue;
    }
    int end = start + size - 1;
    a.range("bucket", start, end);
    for (int i = start; i <= end; ++i) {
      int v = buckets.peek_key(b, 0);
      buckets.remove(b, 0);
      a.set(i, v);
    }
    insertion_sort(a, start, end);
    for (int i = start; i <= end; ++i) {
      a.mark(i, "done");
    }
    start = end + 1;
  }
  if (n > 0) {
    a.range("bucket", 0, -1);
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  bucket_sort(a, t, static_cast<int>(input["buckets"].as_int()), static_cast<int>(input["limit"].as_int()));
}

ALGOVIZ_TOPIC("sorting/bucket-sort", run)

}  // namespace
