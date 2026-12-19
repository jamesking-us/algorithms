// Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops.
#include "algoviz/topic.h"

// Put each value on the leftmost pile whose top is at least as large. Returns the number of piles.
static int deal(AvArray *a, AvBuckets *piles, AvTracer *t) {
  int n = av_array_size(a);
  int count = 0;
  int *top_from = AV_NEW(int, n);  // for each pile, the position in a of the value now on top
  int *before = AV_NEW(int, n);    // for each position, the top of the pile to the left when its value was dealt
  for (int i = 0; i < n; i++) {
    top_from[i] = -1;
    before[i] = -1;
  }
  av_note(t, "Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile");
  for (int i = 0; i < n; i++) {
    av_array_pointer(a, "next", i);
    int value = av_array_get(a, i);
    // Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
    int lo = 0;
    int hi = count;
    while (lo < hi) {
      int mid = (lo + hi) / 2;
      int top = av_buckets_key(piles, mid, av_buckets_size(piles, mid) - 1);
      if (top < value) {
        lo = mid + 1;
      } else {
        hi = mid;
      }
    }
    av_buckets_put(piles, lo, value);
    av_array_mark(a, i, "visited");
    before[i] = lo > 0 ? top_from[lo - 1] : -1;
    top_from[lo] = i;
    if (lo == count) {
      count++;
      av_set(t, "pile count", av_int(count));
    }
  }
  av_array_pointer(a, "next", -1);
  if (count > 0) {
    // Following "the top to the left" back from the last pile spells out an increasing subsequence.
    av_notef(t, "Piles: %d, the length of the longest increasing subsequence; one is marked", count);
    int i = top_from[count - 1];
    while (i >= 0) {
      av_array_mark(a, i, "path");
      i = before[i];
    }
  }
  return count;
}

// Write the values back smallest first. Every pile is sorted with its smallest value on top.
static void merge(AvArray *a, AvBuckets *piles, int count, AvTracer *t) {
  if (count == 0) {
    return;
  }
  av_note(t, "Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it");
  AvPriorityQueue *tops = av_priority_queue(t, "pile tops", NULL);  // entries are piles, ordered by their tops
  for (int p = 0; p < count; p++) {
    int top = av_buckets_key(piles, p, av_buckets_size(piles, p) - 1);
    av_priority_queue_push(tops, p, top);
  }
  for (int k = 0; k < av_array_size(a); k++) {
    int p = av_priority_queue_pop(tops);
    int size = av_buckets_size(piles, p);
    int value = av_buckets_peek_key(piles, p, size - 1);
    av_buckets_remove(piles, p, size - 1);
    av_array_set(a, k, value);
    av_array_mark(a, k, "done");
    if (size > 1) {
      int top = av_buckets_key(piles, p, size - 2);
      av_priority_queue_push(tops, p, top);
    }
  }
}

static void patience_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  AvBuckets *piles = av_buckets(t, "piles", n);  // never more piles than values; the top of a pile is its last entry
  int count = deal(a, piles, t);
  merge(a, piles, count, t);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  patience_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/patience-sort", run);
