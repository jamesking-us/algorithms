// Weighted interval scheduling: the most valuable set of jobs of which no two overlap.
#include "algoviz/topic.h"

enum { FROM = 0, TO = 1, VALUE = 2, BEFORE = 3, BEST = 4 };  // the columns of the table

// Jobs are named A, B, C, ... in input order.
static const char *name(int k) { return av_format("%c", (char)('A' + k)); }

// Draw the job in table row `row` as a bar from its start to its finish, row 1 at the top.
// A NULL state draws it plain.
static void draw(AvPlane *timeline, const int *order, int row, int n, int start, int finish, const char *state) {
  const double y = n + 1 - row;
  av_plane_path(timeline, name(order[row - 1]), ((double[]){start, y, finish, y}), 2, false, state);
}

typedef struct {
  int index;
  int finish;
} Job;

// Earliest finish first; ties stay in input order (av_sort is stable).
static int by_finish(const void *a, const void *b) {
  const Job *x = a;
  const Job *y = b;
  return (x->finish > y->finish) - (x->finish < y->finish);
}

// Return the indices of a set of jobs of greatest total value of which no two overlap.
// There is at least one job, and every job finishes after it starts. One may start at the
// moment another finishes.
static AvInts schedule(const int *starts, const int *finishes, const int *values, int n, AvTracer *t) {
  Job *sorted = AV_NEW(Job, n);
  for (int k = 0; k < n; k++) sorted[k] = (Job){k, finishes[k]};
  av_sort(sorted, n, sizeof sorted[0], by_finish);
  int *order = AV_NEW(int, n);
  const char **names = AV_NEW(const char *, n + 1);
  names[0] = "none";
  for (int k = 0; k < n; k++) {
    order[k] = sorted[k].index;
    names[k + 1] = name(order[k]);
  }
  AvGrid *jobs = av_table(t, "jobs", names, n + 1, ((const char *[]){"from", "to", "value", "p", "best"}), 5);
  int last = finishes[0];
  for (int k = 1; k < n; k++) {
    if (finishes[k] > last) last = finishes[k];
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(last));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(n + 1));
  av_json_put(spec, "x_label", av_str("time"));
  AvPlane *timeline = av_plane(t, "timeline", spec);
  for (int row = 1; row <= n; row++) {
    const int k = order[row - 1];
    av_grid_set(jobs, row, FROM, starts[k]);
    av_grid_set(jobs, row, TO, finishes[k]);
    av_grid_set(jobs, row, VALUE, values[k]);
    av_plane_add_labelled(timeline, starts[k], n + 1 - row, name(k), "dot");
    draw(timeline, order, row, n, starts[k], finishes[k], NULL);
  }
  av_grid_set(jobs, 0, BEST, 0);  // no jobs at all are worth nothing

  for (int j = 1; j <= n; j++) {
    const int start = av_grid_get(jobs, j, FROM);
    draw(timeline, order, j, n, start, av_grid_value(jobs, j, TO), "active");
    av_plane_path(timeline, "start", ((double[]){start, 0.0, start, n + 1}), 2, false, "pivot");
    // p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
    int p = 0;
    int lo = 1, hi = j - 1;
    while (lo <= hi) {
      const int mid = (lo + hi) / 2;
      if (av_grid_get(jobs, mid, TO) <= start) {
        p = mid;
        lo = mid + 1;
      } else {
        hi = mid - 1;
      }
    }
    av_grid_set(jobs, j, BEFORE, p);
    const int value = av_grid_get(jobs, j, VALUE);
    const int with_j = av_grid_get(jobs, p, BEST);         // job j, then the best of rows 1..p
    const int without_j = av_grid_get(jobs, j - 1, BEST);  // the best of rows 1..j-1
    av_grid_set(jobs, j, BEST, value + with_j > without_j ? value + with_j : without_j);
    draw(timeline, order, j, n, start, av_grid_value(jobs, j, TO), NULL);
  }
  av_plane_path(timeline, "start", NULL, 0, false, NULL);
  av_set(t, "best", av_int(av_grid_value(jobs, n, BEST)));

  // Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
  AvInts chosen = {0};
  int j = n;
  while (j > 0) {
    const int p = av_grid_value(jobs, j, BEFORE);
    if (av_grid_value(jobs, j, VALUE) + av_grid_value(jobs, p, BEST) >= av_grid_value(jobs, j - 1, BEST)) {
      av_push(&chosen, order[j - 1]);
      av_grid_mark(jobs, j, BEST, "path");
      draw(timeline, order, j, n, av_grid_value(jobs, j, FROM), av_grid_value(jobs, j, TO), "path");
      for (int k = j - 1; k > p; k--) {  // rows p+1..j-1 all overlap job j
        av_grid_mark(jobs, k, BEST, "rejected");
        draw(timeline, order, k, n, av_grid_value(jobs, k, FROM), av_grid_value(jobs, k, TO), "rejected");
      }
      j = p;
    } else {
      av_grid_mark(jobs, j, BEST, "rejected");
      draw(timeline, order, j, n, av_grid_value(jobs, j, FROM), av_grid_value(jobs, j, TO), "rejected");
      j--;
    }
  }
  for (int a = 0, b = chosen.len - 1; a < b; a++, b--) {
    int x = chosen.items[a];
    chosen.items[a] = chosen.items[b];
    chosen.items[b] = x;
  }
  return chosen;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *starts = av_get(input, "starts");
  schedule(av_as_ints(starts), av_as_ints(av_get(input, "finishes")), av_as_ints(av_get(input, "values")),
           av_len(starts), t);
}

ALGOVIZ_TOPIC("dynamic-programming/weighted-interval-scheduling", run);
