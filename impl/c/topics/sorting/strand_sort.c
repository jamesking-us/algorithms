// Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat.
#include "algoviz/topic.h"

// Move an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
// value at least as large as the last one taken. The rest close up at the front. Returns its length.
static int pull_strand(AvArray *a, AvArray *strand, int remaining) {
  av_array_pointer(a, "read", 0);
  int first = av_array_get(a, 0);
  av_array_set(strand, 0, first);
  int length = 1;
  int last = first;
  int keep = 0;  // values that stay are packed into a[0..keep-1]
  for (int i = 1; i < remaining; i++) {
    av_array_pointer(a, "read", i);
    int value = av_array_get(a, i);
    if (value >= last) {
      av_array_set(strand, length, value);
      length++;
      last = value;
    } else {
      if (keep != i) {
        av_array_set(a, keep, value);
      }
      keep++;
    }
  }
  av_array_pointer(a, "read", -1);
  av_array_range(a, "unsorted", 0, keep - 1);
  return length;
}

// Merge the strand with the sorted a[sorted_from..n-1] into a[sorted_from-length..n-1], front to back.
// The slots just before the sorted part are free: exactly `length` values left the unsorted part.
static void merge(AvArray *a, AvArray *strand, int length, int sorted_from) {
  int n = av_array_size(a);
  int k = sorted_from - length;  // next slot to fill
  int i = sorted_from;           // next sorted value
  int j = 0;                     // next strand value
  av_array_range(a, "sorted", k, n - 1);
  while (j < length) {  // once the strand is used up, the rest of the sorted part is already in place
    int take = av_array_get(strand, j);
    if (i < n) {
      int here = av_array_get(a, i);
      if (here <= take) {
        take = here;
        i++;
      } else {
        j++;
      }
    } else {
      j++;
    }
    av_array_set(a, k, take);
    k++;
  }
  av_array_extent(strand, 0, av_array_size(strand));
}

// Sort a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back.
static void strand_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  AvArray *strand = av_array(t, "strand", AV_NEW(int, n), n);
  av_array_extent(strand, 0, n);
  int remaining = n;    // a[0..remaining-1] is still unsorted
  int sorted_from = n;  // a[sorted_from..n-1] is sorted
  int strands = 0;
  av_note(t, "Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back");
  while (remaining > 0) {
    strands++;
    av_set(t, "strands", av_int(strands));
    int length = pull_strand(a, strand, remaining);
    remaining -= length;
    merge(a, strand, length, sorted_from);
    sorted_from -= length;
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
  av_array_range(a, "sorted", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  strand_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/strand-sort", run);
