// Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Run {
  int start;
  int length;
};

// What the run at this height of the stack is called on screen: "1st run" is the bottom one.
std::string run_name(int depth) {
  static const char* const suffixes[] = {"st", "nd", "rd"};
  return std::to_string(depth + 1) + (depth < 3 ? suffixes[depth] : "th") + " run";
}

std::string lengths(const std::vector<Run>& runs) {
  std::string text;
  for (const Run& run : runs) {
    if (!text.empty()) {
      text += ", ";
    }
    text += std::to_string(run.length);
  }
  return text;
}

// Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising.
int count_run(TracedArray& a, Tracer& t, int lo) {
  int n = a.size();
  int hi = lo + 1;
  if (hi == n) {
    return 1;
  }
  if (a.less(hi, lo)) {
    // Falling. It must fall strictly: reversing a run that held equal values would swap their order.
    while (hi + 1 < n && a.less(hi + 1, hi)) {
      ++hi;
    }
    t.note("Positions " + std::to_string(lo) + " to " + std::to_string(hi) +
           " fall strictly: reverse them to make a rising run");
    for (int i = lo, j = hi; i < j; ++i, --j) {
      a.swap(i, j);
    }
  } else {
    while (hi + 1 < n && !a.less(hi + 1, hi)) {
      ++hi;
    }
  }
  return hi - lo + 1;
}

// Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.)
void insertion_sort(TracedArray& a, int lo, int hi, int start) {
  for (int i = start; i <= hi; ++i) {
    int j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      --j;
    }
  }
}

// Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order.
void merge(TracedArray& a, TracedArray& buffer, int lo, int mid, int hi) {
  int left = mid - lo;
  int count = hi - lo + 1;
  buffer.range("left run", 0, left - 1);
  buffer.range("right run", left, count - 1);
  for (int c = 0; c < count; ++c) {
    buffer.set(c, a.get(lo + c));
  }
  int i = 0;
  int j = left;
  int k = lo;
  while (i < left) {  // once the left run is used up, what remains of the right run is already in place
    // Take from the right run only if its value is strictly smaller, so equal values keep their order.
    if (j < count && buffer.less(j, i)) {
      a.set(k, buffer.get(j));
      ++j;
    } else {
      a.set(k, buffer.get(i));
      ++i;
    }
    ++k;
  }
  buffer.range("left run", 0, -1);
  buffer.range("right run", 0, -1);
  buffer.extent(0, buffer.size());
}

// Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack.
void merge_at(TracedArray& a, TracedArray& buffer, Tracer& t, std::vector<Run>& runs, int k) {
  Run left = runs[k];
  Run right = runs[k + 1];
  merge(a, buffer, left.start, right.start, right.start + right.length - 1);
  runs[k] = {left.start, left.length + right.length};
  runs.erase(runs.begin() + k + 1);
  int depth = static_cast<int>(runs.size());
  a.range(run_name(depth), 0, -1);
  for (int i = k; i < depth; ++i) {
    a.range(run_name(i), runs[i].start, runs[i].start + runs[i].length - 1);
  }
  t.set("run lengths", lengths(runs));
}

// Merge until, reading down the stack, each run is longer than the one above it
// and longer than the two above it together.
void merge_collapse(TracedArray& a, TracedArray& buffer, Tracer& t, std::vector<Run>& runs) {
  while (runs.size() > 1) {
    int k = static_cast<int>(runs.size()) - 2;  // runs[k] and runs[k + 1] are the top two
    int x = runs[k].length;
    int y = runs[k + 1].length;
    std::string reason;
    if (k > 0 && runs[k - 1].length <= x + y) {
      int w = runs[k - 1].length;
      reason = "Lengths " + std::to_string(w) + ", " + std::to_string(x) + ", " + std::to_string(y) + ": " +
               std::to_string(w) + " is not more than " + std::to_string(x) + " + " + std::to_string(y);
      if (w < y) {
        --k;  // merge the middle run into the shorter of its neighbours
      }
    } else if (k > 1 && runs[k - 2].length <= runs[k - 1].length + x) {
      int v = runs[k - 2].length;
      int w = runs[k - 1].length;
      reason = "Lengths " + std::to_string(v) + ", " + std::to_string(w) + ", " + std::to_string(x) + ": " +
               std::to_string(v) + " is not more than " + std::to_string(w) + " + " + std::to_string(x);
      if (w < y) {
        --k;
      }
    } else if (x <= y) {
      reason = "Lengths " + std::to_string(x) + ", " + std::to_string(y) + ": " + std::to_string(x) +
               " is not more than " + std::to_string(y);
    } else {
      break;
    }
    t.note(reason + ". Merge the " + run_name(k) + " with the " + run_name(k + 1));
    merge_at(a, buffer, t, runs, k);
  }
}

// Sort a. Stable: equal values keep their order. Runs shorter than min_run are extended to it.
// CPython and Java choose min_run between 32 and 64 from the length of the array.
void timsort(TracedArray& a, Tracer& t, int min_run) {
  int n = a.size();
  // Scratch space for merging, empty between merges.
  TracedArray buffer = t.array("buffer", std::vector<int>(static_cast<std::size_t>(n), 0));
  buffer.extent(0, n);
  std::vector<Run> runs;  // the stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends
  int lo = 0;
  if (n > 0) {
    a.range("rest", 0, n - 1);  // the part of the input that is not in a run yet
  }
  while (lo < n) {
    int length = count_run(a, t, lo);
    int depth = static_cast<int>(runs.size());
    a.range(run_name(depth), lo, lo + length - 1);
    int forced = std::min(min_run, n - lo);
    if (length < forced) {
      t.note("Only " + std::to_string(length) + " in order: extend the run to " + std::to_string(forced) +
             " values by insertion sort");
      a.range(run_name(depth), lo, lo + forced - 1);
      insertion_sort(a, lo, lo + forced - 1, lo + length);
      length = forced;
    }
    runs.push_back({lo, length});
    lo += length;
    a.range("rest", lo, n - 1);
    t.set("run lengths", lengths(runs));
    merge_collapse(a, buffer, t, runs);
  }
  if (runs.size() > 1) {
    t.note("The input is used up: merge the runs that are left, from the top of the stack down");
  }
  while (runs.size() > 1) {
    int k = static_cast<int>(runs.size()) - 2;
    if (k > 0 && runs[k - 1].length < runs[k + 1].length) {
      --k;
    }
    merge_at(a, buffer, t, runs, k);
  }
  if (n > 0) {
    a.range(run_name(0), 0, -1);
  }
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  timsort(a, t, static_cast<int>(input["min_run"].as_int()));
}

ALGOVIZ_TOPIC("sorting/timsort", run)

}  // namespace
