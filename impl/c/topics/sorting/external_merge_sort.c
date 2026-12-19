// External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.
#include "algoviz/topic.h"

// The first and last position of a sorted run on a disk.
typedef struct {
  int first;
  int last;
} Run;

typedef AV_VEC(Run) Runs;

// What a run is called on screen: "1st run" is the leftmost on its disk.
static const char *run_name(int index) {
  static const char *const suffixes[] = {"st", "nd", "rd"};
  return av_format("%d%s run", index + 1, index < 3 ? suffixes[index] : "th");
}

// Sort a[0..n-1] in memory. Any in-memory sort will do here.
static void insertion_sort(AvArray *a, int n) {
  for (int i = 1; i < n; i++) {
    int j = i;
    while (j > 0 && av_array_less(a, j, j - 1)) {
      av_array_swap(a, j - 1, j);
      j--;
    }
  }
}

// The data is on a disk and only `memory_size` values fit in memory at once.
//
// A merge takes up to `fan_in` runs at a time. It keeps the front value of each in memory and
// uses the slots that are left as an output buffer, so it needs 2 <= fan_in < memory_size.
typedef struct {
  AvTracer *t;
  int n;
  AvArray *disk_a;
  AvArray *disk_b;
  AvArray *memory;
  int memory_size;
  int fan_in;
  int passes;
  int reads;   // values read from a disk
  int writes;  // values written to a disk
} ExternalMergeSort;

// The data starts on disk A. Each merge pass reads one disk and writes the other.
static void sorter_init(ExternalMergeSort *s, AvTracer *t, const int *values, int n, int memory_size, int fan_in) {
  s->t = t;
  s->n = n;
  s->disk_a = av_array(t, "disk A", values, n);
  s->disk_b = av_array(t, "disk B", AV_NEW(int, n), n);
  s->memory = av_array(t, "memory", AV_NEW(int, memory_size), memory_size);
  s->memory_size = memory_size;
  s->fan_in = fan_in;
  s->passes = 0;
  s->reads = 0;
  s->writes = 0;
  av_array_extent(s->disk_b, 0, n);
  av_array_extent(s->memory, 0, memory_size);
}

static AvArray *disk(ExternalMergeSort *s, int which) { return which == 0 ? s->disk_a : s->disk_b; }

static void start_pass(ExternalMergeSort *s, const char *what) {
  s->passes++;
  av_set(s->t, "passes", av_int(s->passes));
  av_notef(s->t, "Pass %d: %s", s->passes, what);
}

static void show_io(ExternalMergeSort *s) {
  av_set(s->t, "disk I/O", av_str(av_format("%d read, %d written", s->reads, s->writes)));
}

// Read the value at `position` of a run into its slot in memory. The run now starts one further on.
static void read_front(ExternalMergeSort *s, AvArray *source, int slot, int run, int position, int last) {
  int v = av_array_get(source, position);
  av_array_set(s->memory, slot, v);
  s->reads++;
  av_array_range(source, run_name(run), position + 1, last);
}

// Pass 1: read a memory-load at a time, sort it in memory and write it back as a run.
static Runs make_runs(ExternalMergeSort *s) {
  start_pass(s, "read the input one memory-load at a time, sort it, and write it back as a run");
  Runs runs = {0};
  for (int lo = 0; lo < s->n; lo += s->memory_size) {
    int hi = (lo + s->memory_size < s->n ? lo + s->memory_size : s->n) - 1;
    av_array_range(s->disk_a, "chunk", lo, hi);
    for (int i = lo; i <= hi; i++) {
      int v = av_array_get(s->disk_a, i);
      av_array_set(s->memory, i - lo, v);
    }
    s->reads += hi - lo + 1;
    show_io(s);
    insertion_sort(s->memory, hi - lo + 1);
    for (int i = lo; i <= hi; i++) {
      av_array_set(s->disk_a, i, av_array_peek(s->memory, i - lo));
    }
    s->writes += hi - lo + 1;
    show_io(s);
    av_array_extent(s->memory, 0, s->memory_size);
    av_array_range(s->disk_a, run_name(runs.len), lo, hi);
    av_push(&runs, (Run){lo, hi});
  }
  if (s->n > 0) {
    av_array_range(s->disk_a, "chunk", 0, -1);
  }
  return runs;
}

// Merge runs[first .. first+count-1] of the source into one run at the same positions of the target.
static Run merge(ExternalMergeSort *s, AvArray *source, const Runs *runs, int first, int count, AvArray *target,
                 int index) {
  AvArray *memory = s->memory;
  int start = runs->items[first].first;
  int end = runs->items[first + count - 1].last;
  int capacity = s->memory_size - count;  // the output buffer is whatever the run fronts leave free
  av_array_range(target, run_name(index), start, end);  // where the merged run will be
  av_array_range(memory, "fronts", 0, count - 1);
  av_array_range(memory, "output buffer", count, s->memory_size - 1);
  AvInts next_unread = {0};
  for (int r = 0; r < count; r++) {
    av_push(&next_unread, runs->items[first + r].first);
  }
  for (int r = 0; r < count; r++) {  // slot r of memory holds the front value of the r-th of these runs
    read_front(s, source, r, first + r, next_unread.items[r], runs->items[first + r].last);
    next_unread.items[r]++;
  }
  AvInts live = {0};  // the runs that still have a front value in memory
  for (int r = 0; r < count; r++) {
    av_push(&live, r);
  }
  int written = start;  // where on the target the next value goes
  int buffered = 0;
  while (live.len > 0) {
    int best = live.items[0];
    for (int k = 1; k < live.len; k++) {
      if (av_array_less(memory, live.items[k], best)) {  // strictly smaller, so equal values leave in the order of their runs
        best = live.items[k];
      }
    }
    av_array_set(memory, count + buffered, av_array_peek(memory, best));
    buffered++;
    if (next_unread.items[best] <= runs->items[first + best].last) {
      read_front(s, source, best, first + best, next_unread.items[best], runs->items[first + best].last);
      next_unread.items[best]++;
    } else {
      av_array_mark(memory, best, "rejected");  // this run is used up
      av_remove(&live, av_ints_index(&live, best));
    }
    if (buffered == capacity || live.len == 0) {  // the buffer is full, or nothing more is coming: write it out
      for (int i = 0; i < buffered; i++) {
        av_array_set(target, written + i, av_array_peek(memory, count + i));
      }
      av_array_extent(memory, count, s->memory_size);
      s->writes += buffered;
      show_io(s);
      written += buffered;
      buffered = 0;
    }
  }
  for (int r = 0; r < count; r++) {
    av_array_mark(memory, r, "idle");
  }
  av_array_range(memory, "fronts", 0, -1);
  av_array_range(memory, "output buffer", 0, -1);
  av_array_extent(memory, 0, s->memory_size);
  return (Run){start, end};
}

// Merge the runs on one disk, fan_in at a time, into longer runs on the other. Return the new runs.
static Runs merge_pass(ExternalMergeSort *s, int source, const Runs *runs) {
  start_pass(s, av_format("merge the runs %d at a time onto %s", s->fan_in, source == 0 ? "disk B" : "disk A"));
  AvArray *target = disk(s, 1 - source);
  Runs merged = {0};
  int total = runs->len;
  for (int first = 0; first < total; first += s->fan_in) {
    int count = s->fan_in < total - first ? s->fan_in : total - first;
    Run run = merge(s, disk(s, source), runs, first, count, target, merged.len);
    av_push(&merged, run);
  }
  av_array_extent(disk(s, source), 0, s->n);  // the old runs are no longer needed: their space is free again
  return merged;
}

// Sort the data and return which disk it ends up on: 0 for A, 1 for B.
static int sorter_sort(ExternalMergeSort *s) {
  Runs runs = make_runs(s);
  int source = 0;
  while (runs.len > 1) {
    runs = merge_pass(s, source, &runs);
    source = 1 - source;
  }
  AvArray *result = disk(s, source);
  if (s->n > 0) {
    av_array_range(result, run_name(0), 0, -1);
  }
  for (int i = 0; i < s->n; i++) {
    av_array_mark(result, i, "done");
  }
  return source;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  ExternalMergeSort sorter;
  sorter_init(&sorter, t, av_as_ints(values), av_len(values), (int)av_get_int(input, "memory"),
              (int)av_get_int(input, "fan_in"));
  sorter_sort(&sorter);
}

ALGOVIZ_TOPIC("sorting/external-merge-sort", run);
