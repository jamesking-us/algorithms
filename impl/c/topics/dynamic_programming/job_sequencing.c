// Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.
#include "algoviz/topic.h"

enum { DEADLINE = 0, PROFIT = 1, SLOT = 2 };  // the columns of the jobs table

// Jobs are named A, B, C, ... in input order.
static const char *name(int k) { return av_format("%c", (char)('A' + k)); }

typedef struct {
  int index;
  int profit;
} Job;

// Most profitable first; ties stay in input order (av_sort is stable).
static int by_profit(const void *a, const void *b) {
  const Job *x = a;
  const Job *y = b;
  return (x->profit < y->profit) - (x->profit > y->profit);
}

// Each job takes one unit of time and earns its profit if it is done by its deadline.
// Return the job done in each time slot 1, 2, ... (by input index), or -1 for an idle slot.
//
// There is at least one job, every deadline is at least 1, and every profit is positive.
static int *sequence(const int *deadlines, const int *profits, int n, AvTracer *t) {
  Job *sorted = AV_NEW(Job, n);
  for (int k = 0; k < n; k++) sorted[k] = (Job){k, profits[k]};
  av_sort(sorted, n, sizeof sorted[0], by_profit);
  int *order = AV_NEW(int, n);
  const char **names = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    order[k] = sorted[k].index;
    names[k] = name(order[k]);
  }
  AvGrid *jobs = av_table(t, "jobs", names, n, ((const char *[]){"deadline", "profit", "slot"}), 3);
  for (int row = 0; row < n; row++) {
    av_grid_set(jobs, row, DEADLINE, deadlines[order[row]]);
    av_grid_set(jobs, row, PROFIT, profits[order[row]]);
  }
  int last = deadlines[0];
  for (int k = 1; k < n; k++) {
    if (deadlines[k] > last) last = deadlines[k];
  }
  const char **slot_names = AV_NEW(const char *, last);
  for (int s = 1; s <= last; s++) {
    slot_names[s - 1] = av_format("%d", s);
  }
  AvGrid *slots = av_table(t, "slots", ((const char *[]){"profit"}), 1, slot_names, last);  // an empty slot reads 0

  int *done_in = AV_NEW(int, last);
  for (int s = 0; s < last; s++) done_in[s] = -1;
  int total = 0;
  for (int row = 0; row < n; row++) {
    const int deadline = av_grid_get(jobs, row, DEADLINE);
    const int profit = av_grid_get(jobs, row, PROFIT);
    // The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
    int slot = deadline;
    while (slot >= 1 && av_grid_get(slots, 0, slot - 1) != 0) {
      slot--;
    }
    if (slot >= 1) {
      av_grid_set(slots, 0, slot - 1, profit);
      av_grid_set(jobs, row, SLOT, slot);
      av_grid_mark(jobs, row, PROFIT, "path");
      done_in[slot - 1] = order[row];
      total += profit;
      av_set(t, "profit", av_int(total));
    } else {
      av_grid_mark(jobs, row, PROFIT, "rejected");  // every slot up to its deadline is taken
    }
  }
  return done_in;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *deadlines = av_get(input, "deadlines");
  sequence(av_as_ints(deadlines), av_as_ints(av_get(input, "profits")), av_len(deadlines), t);
}

ALGOVIZ_TOPIC("dynamic-programming/job-sequencing", run);
