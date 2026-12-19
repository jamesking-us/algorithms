// Jump search: jump ahead in blocks of about the square root of n, then scan one block.
#include "algoviz/topic.h"

// The largest r with r * r <= n, counted up exactly so every language agrees.
static int integer_sqrt(int n) {
  int r = 0;
  while ((r + 1) * (r + 1) <= n) {
    r++;
  }
  return r;
}

// How many elements binary search would read to find target, untraced, for comparison.
static int binary_search_probes(const AvArray *a, int target) {
  int lo = 0;
  int hi = av_array_size(a) - 1;
  int probes = 0;
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    probes++;
    if (av_array_peek(a, mid) == target) break;
    if (av_array_peek(a, mid) < target) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  return probes;
}

// Return an index of target in the sorted array a, or -1 if it is absent.
static int jump_search(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  av_set(t, "binary search probes", av_int(binary_search_probes(a, target)));
  int n = av_array_size(a);
  if (n == 0) return -1;
  int step = integer_sqrt(n) > 1 ? integer_sqrt(n) : 1;
  av_set(t, "step", av_int(step));
  int probes = 0;

  // Jump: look at the last element of each block until it is not less than the target.
  int start = 0;
  int end = step < n ? step : n;
  av_array_range(a, "block", start, end - 1);
  av_array_pointer(a, "jump", end - 1);
  probes++;
  av_set(t, "probes", av_int(probes));
  while (av_array_get(a, end - 1) < target) {
    av_array_mark(a, end - 1, "rejected");  // the whole block is smaller than the target
    start = end;
    if (start >= n) {
      av_array_pointer(a, "jump", -1);
      av_array_range(a, "block", 1, 0);
      av_note(t, "Every block ends below the target: it is not in the array");
      return -1;
    }
    end = start + step < n ? start + step : n;
    av_array_range(a, "block", start, end - 1);
    av_array_pointer(a, "jump", end - 1);
    probes++;
    av_set(t, "probes", av_int(probes));
  }
  av_array_pointer(a, "jump", -1);

  // Scan: the target, if present, is in this block.
  for (int i = start; i < end; i++) {
    av_array_pointer(a, "scan", i);
    probes++;
    av_set(t, "probes", av_int(probes));
    int value = av_array_get(a, i);
    if (value == target) {
      av_array_mark(a, i, "path");
      return i;
    }
    if (value > target) break;
    av_array_mark(a, i, "rejected");
  }
  av_array_pointer(a, "scan", -1);
  av_note(t, "The scan passed the target's place: it is not in the array");
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  jump_search(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/jump-search", run);
