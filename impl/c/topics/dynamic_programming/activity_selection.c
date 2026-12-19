// Activity selection: fit the most activities into one room by always taking the one that finishes first.
#include "algoviz/topic.h"

enum { START = 0, FINISH = 1 };  // the columns of the table

// Activities are named A, B, C, ... in input order.
static const char *name(int k) { return av_format("%c", (char)('A' + k)); }

typedef struct {
  int index;
  int finish;
} Activity;

// Earliest finish first; ties stay in input order (av_sort is stable).
static int by_finish(const void *a, const void *b) {
  const Activity *x = a;
  const Activity *y = b;
  return (x->finish > y->finish) - (x->finish < y->finish);
}

// Return the indices of a largest set of activities of which no two overlap.
// Every activity finishes after it starts. One may start at the moment another finishes.
static AvInts select_activities(const int *starts, const int *finishes, int n, AvTracer *t) {
  Activity *sorted = AV_NEW(Activity, n);
  for (int k = 0; k < n; k++) sorted[k] = (Activity){k, finishes[k]};
  av_sort(sorted, n, sizeof sorted[0], by_finish);
  int *order = AV_NEW(int, n);
  const char **names = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    order[k] = sorted[k].index;
    names[k] = name(order[k]);
  }
  AvGrid *table = av_table(t, "activities", names, n, ((const char *[]){"from", "to"}), 2);
  for (int row = 0; row < n; row++) {
    av_grid_set(table, row, START, starts[order[row]]);
    av_grid_set(table, row, FINISH, finishes[order[row]]);
  }

  AvInts chosen = {0};
  int free_from = 0;  // when the last chosen activity finishes
  for (int row = 0; row < n; row++) {
    const int start = av_grid_get(table, row, START);
    if (chosen.len == 0 || start >= free_from) {
      av_push(&chosen, order[row]);
      free_from = av_grid_get(table, row, FINISH);
      av_set(t, "free from", av_int(free_from));
      av_grid_mark(table, row, START, "path");
      av_grid_mark(table, row, FINISH, "path");
    } else {
      av_grid_mark(table, row, START, "rejected");  // it starts before the room is free
      av_grid_mark(table, row, FINISH, "rejected");
    }
  }
  av_set(t, "chosen", av_int(chosen.len));
  return chosen;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *starts = av_get(input, "starts");
  select_activities(av_as_ints(starts), av_as_ints(av_get(input, "finishes")), av_len(starts), t);
}

ALGOVIZ_TOPIC("dynamic-programming/activity-selection", run);
