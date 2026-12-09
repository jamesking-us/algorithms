// Jump search: jump ahead in blocks of about the square root of n, then scan one block.
#include <algorithm>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The largest r with r * r <= n, counted up exactly so every language agrees.
int integer_sqrt(int n) {
  int r = 0;
  while ((r + 1) * (r + 1) <= n) {
    r++;
  }
  return r;
}

// How many elements binary search would read to find target, untraced, for comparison.
int binary_search_probes(const TracedArray& a, int target) {
  int lo = 0;
  int hi = a.size() - 1;
  int probes = 0;
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    probes++;
    if (a.peek(mid) == target) break;
    if (a.peek(mid) < target) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  return probes;
}

// Return an index of target in the sorted array a, or -1 if it is absent.
int jump_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  t.set("binary search probes", binary_search_probes(a, target));
  int n = a.size();
  if (n == 0) return -1;
  int step = std::max(integer_sqrt(n), 1);
  t.set("step", step);
  int probes = 0;

  // Jump: look at the last element of each block until it is not less than the target.
  int start = 0;
  int end = std::min(step, n);
  a.range("block", start, end - 1);
  a.pointer("jump", end - 1);
  probes++;
  t.set("probes", probes);
  while (a.get(end - 1) < target) {
    a.mark(end - 1, "rejected");  // the whole block is smaller than the target
    start = end;
    if (start >= n) {
      a.pointer("jump", -1);
      a.range("block", 1, 0);
      t.note("Every block ends below the target: it is not in the array");
      return -1;
    }
    end = std::min(start + step, n);
    a.range("block", start, end - 1);
    a.pointer("jump", end - 1);
    probes++;
    t.set("probes", probes);
  }
  a.pointer("jump", -1);

  // Scan: the target, if present, is in this block.
  for (int i = start; i < end; i++) {
    a.pointer("scan", i);
    probes++;
    t.set("probes", probes);
    int value = a.get(i);
    if (value == target) {
      a.mark(i, "path");
      return i;
    }
    if (value > target) break;
    a.mark(i, "rejected");
  }
  a.pointer("scan", -1);
  t.note("The scan passed the target's place: it is not in the array");
  return -1;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  jump_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/jump-search", run)

}  // namespace
