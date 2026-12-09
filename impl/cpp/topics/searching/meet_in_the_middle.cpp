// Meet in the middle: subset sum by listing the sums of each half and matching them up.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.
// Entry `mask` is the subset that holds values[lo + k] exactly when bit k of mask is set.
void subset_sums(TracedArray& values, int lo, int hi, TracedArray& sums) {
  sums.set(0, 0);
  int size = 1;
  for (int k = 0; k < hi - lo; k++) {
    values.pointer("item", lo + k);
    int value = values.get(lo + k);
    for (int mask = 0; mask < size; mask++) {  // every subset so far, now with the item added
      int total = sums.get(mask);
      sums.set(size + mask, total + value);
    }
    size *= 2;
  }
  values.pointer("item", -1);
}

// Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.
// masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
void sorted_subset_sums(TracedArray& values, int lo, int hi, TracedArray& sums, std::vector<int>& masks) {
  sums.set(0, 0);
  masks[0] = 0;
  int size = 1;
  for (int k = 0; k < hi - lo; k++) {
    values.pointer("item", lo + k);
    int value = values.get(lo + k);
    // The old sums, and the old sums plus the item, are two sorted lists. Merge them from
    // the back, so that no old sum is overwritten before it is read.
    int i = size - 1;
    int j = size - 1;
    for (int out = 2 * size - 1; out >= 0; out--) {
      if (j < 0) break;  // the old sums that are left are already in place
      int with_item = sums.get(j) + value;
      if (i >= 0) {
        int without = sums.get(i);
        if (without > with_item) {
          sums.set(out, without);
          masks[static_cast<std::size_t>(out)] = masks[static_cast<std::size_t>(i)];
          i--;
          continue;
        }
      }
      sums.set(out, with_item);
      masks[static_cast<std::size_t>(out)] = masks[static_cast<std::size_t>(j)] | (1 << k);
      j--;
    }
    size *= 2;
  }
  values.pointer("item", -1);
}

// Binary search the sorted sums for need; return its index or -1.
int find(TracedArray& sums, int need) {
  int lo = 0;
  int hi = sums.size() - 1;
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    sums.pointer("mid", mid);
    int value = sums.get(mid);
    if (value == need) return mid;
    if (value < need) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  sums.pointer("mid", -1);
  return -1;
}

// The indices that a subset mask of the half starting at lo picks.
std::vector<int> chosen(int lo, int mask) {
  std::vector<int> picked;
  for (int k = 0; mask > 0; k++) {
    if (mask % 2 == 1) picked.push_back(lo + k);
    mask /= 2;
  }
  return picked;
}

// Is there a subset of values that adds up to target?
bool subset_sum(TracedArray& values, Tracer& t, int target) {
  t.set("target", target);
  int n = values.size();
  int half = n / 2;
  values.range("left half", 0, half - 1);
  values.range("right half", half, n - 1);
  t.set("brute force sums", 1 << n);
  t.set("sums listed", (1 << half) + (1 << (n - half)));

  TracedArray left = t.array("left sums", std::vector<int>(std::size_t{1} << half, 0));
  subset_sums(values, 0, half, left);
  TracedArray right = t.array("right sums", std::vector<int>(std::size_t{1} << (n - half), 0));
  std::vector<int> right_subsets(static_cast<std::size_t>(right.size()), 0);
  sorted_subset_sums(values, half, n, right, right_subsets);

  // For each left sum, the right half must supply exactly what is missing.
  for (int i = 0; i < left.size(); i++) {
    left.pointer("i", i);
    int need = target - left.get(i);
    t.set("need", need);
    int j = find(right, need);
    if (j >= 0) {
      left.mark(i, "path");
      right.mark(j, "path");
      std::vector<int> picked = chosen(0, i);
      for (int index : chosen(half, right_subsets[static_cast<std::size_t>(j)])) picked.push_back(index);
      std::string subset;
      for (int index : picked) {
        values.mark(index, "path");
        subset += (subset.empty() ? "" : " + ") + std::to_string(values.peek(index));
      }
      t.set("subset", subset.empty() ? std::string("empty") : subset);
      return true;
    }
    left.mark(i, "rejected");
  }
  left.pointer("i", -1);
  t.note("No left sum has its partner on the right: no subset adds up to the target");
  return false;
}

void run(const Json& input, Tracer& t) {
  TracedArray values = t.array("values", input["values"]);
  subset_sum(values, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/meet-in-the-middle", run)

}  // namespace
