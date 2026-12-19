// Meet in the middle: subset sum by listing the sums of each half and matching them up.
#include "algoviz/topic.h"

// Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.
// Entry `mask` is the subset that holds values[lo + k] exactly when bit k of mask is set.
static void subset_sums(AvArray *values, int lo, int hi, AvArray *sums) {
  av_array_set(sums, 0, 0);
  int size = 1;
  for (int k = 0; k < hi - lo; k++) {
    av_array_pointer(values, "item", lo + k);
    int value = av_array_get(values, lo + k);
    for (int mask = 0; mask < size; mask++) {  // every subset so far, now with the item added
      int total = av_array_get(sums, mask);
      av_array_set(sums, size + mask, total + value);
    }
    size *= 2;
  }
  av_array_pointer(values, "item", -1);
}

// Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.
// masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
static void sorted_subset_sums(AvArray *values, int lo, int hi, AvArray *sums, int *masks) {
  av_array_set(sums, 0, 0);
  masks[0] = 0;
  int size = 1;
  for (int k = 0; k < hi - lo; k++) {
    av_array_pointer(values, "item", lo + k);
    int value = av_array_get(values, lo + k);
    // The old sums, and the old sums plus the item, are two sorted lists. Merge them from
    // the back, so that no old sum is overwritten before it is read.
    int i = size - 1;
    int j = size - 1;
    for (int out = 2 * size - 1; out >= 0; out--) {
      if (j < 0) break;  // the old sums that are left are already in place
      int with_item = av_array_get(sums, j) + value;
      if (i >= 0) {
        int without = av_array_get(sums, i);
        if (without > with_item) {
          av_array_set(sums, out, without);
          masks[out] = masks[i];
          i--;
          continue;
        }
      }
      av_array_set(sums, out, with_item);
      masks[out] = masks[j] | (1 << k);
      j--;
    }
    size *= 2;
  }
  av_array_pointer(values, "item", -1);
}

// Binary search the sorted sums for need; return its index or -1.
static int find(AvArray *sums, int need) {
  int lo = 0;
  int hi = av_array_size(sums) - 1;
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    av_array_pointer(sums, "mid", mid);
    int value = av_array_get(sums, mid);
    if (value == need) return mid;
    if (value < need) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  av_array_pointer(sums, "mid", -1);
  return -1;
}

// Add the indices that a subset mask of the half starting at lo picks.
static void chosen(AvInts *picked, int lo, int mask) {
  for (int k = 0; mask > 0; k++) {
    if (mask % 2 == 1) av_push(picked, lo + k);
    mask /= 2;
  }
}

// Is there a subset of values that adds up to target?
static bool subset_sum(AvArray *values, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  int n = av_array_size(values);
  int half = n / 2;
  av_array_range(values, "left half", 0, half - 1);
  av_array_range(values, "right half", half, n - 1);
  av_set(t, "brute force sums", av_int(1 << n));
  av_set(t, "sums listed", av_int((1 << half) + (1 << (n - half))));

  AvArray *left = av_array(t, "left sums", AV_NEW(int, 1 << half), 1 << half);
  subset_sums(values, 0, half, left);
  AvArray *right = av_array(t, "right sums", AV_NEW(int, 1 << (n - half)), 1 << (n - half));
  int *right_subsets = AV_NEW(int, av_array_size(right));
  sorted_subset_sums(values, half, n, right, right_subsets);

  // For each left sum, the right half must supply exactly what is missing.
  for (int i = 0; i < av_array_size(left); i++) {
    av_array_pointer(left, "i", i);
    int need = target - av_array_get(left, i);
    av_set(t, "need", av_int(need));
    int j = find(right, need);
    if (j >= 0) {
      av_array_mark(left, i, "path");
      av_array_mark(right, j, "path");
      AvInts picked = {0};
      chosen(&picked, 0, i);
      chosen(&picked, half, right_subsets[j]);
      char *subset = "";
      for (int k = 0; k < picked.len; k++) {
        int index = picked.items[k];
        av_array_mark(values, index, "path");
        subset = av_format("%s%s%d", subset, subset[0] == '\0' ? "" : " + ", av_array_peek(values, index));
      }
      av_set(t, "subset", av_str(subset[0] == '\0' ? "empty" : subset));
      return true;
    }
    av_array_mark(left, i, "rejected");
  }
  av_array_pointer(left, "i", -1);
  av_note(t, "No left sum has its partner on the right: no subset adds up to the target");
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *values = av_array_json(t, "values", av_get(input, "values"));
  subset_sum(values, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/meet-in-the-middle", run);
