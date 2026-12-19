// Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
// is, if there is still an order in which every process can be given the rest of its maximum claim,
// finish, and hand back everything it holds. The safety check searches for that order.
#include "algoviz/topic.h"

enum { AVAILABLE = 0, WORK = 1 };  // rows of the "available" table

typedef struct {
  AvTracer *t;
  AvGrid *allocation;
  const char *const *processes;
  int n;
  int m;
  AvGrid *need;
  AvGrid *available;
  AvQueue *sequence;
  bool **marked;  // need cells that carry a mark
} Banker;

static Banker new_banker(AvTracer *t, AvGrid *allocation, AvGrid *maximum, const int *available,
                         const char *const *processes, const char *const *resources) {
  Banker b = {t, allocation, processes, av_grid_rows(allocation), av_grid_cols(allocation), NULL, NULL, NULL, NULL};
  b.need = av_table(t, "need", processes, b.n, resources, b.m);
  static const char *const rows[] = {"available", "work"};
  b.available = av_table(t, "available", rows, 2, resources, b.m);
  b.sequence = av_queue(t, "safe sequence", NULL);
  b.marked = AV_NEW(bool *, b.n > 0 ? b.n : 1);
  for (int i = 0; i < b.n; i++) b.marked[i] = AV_NEW(bool, b.m > 0 ? b.m : 1);
  for (int i = 0; i < b.n; i++) {
    for (int r = 0; r < b.m; r++) {
      int most = av_grid_get(maximum, i, r);
      int held = av_grid_get(b.allocation, i, r);
      av_grid_set(b.need, i, r, most - held);  // what process i may still ask for
    }
  }
  for (int r = 0; r < b.m; r++) av_grid_set(b.available, AVAILABLE, r, available[r]);
  return b;
}

static void mark(Banker *b, int i, int r, const char *state) {
  av_grid_mark(b->need, i, r, state);
  b->marked[i][r] = true;
}

static void clear_marks(Banker *b) {
  for (int i = 0; i < b->n; i++) {
    for (int r = 0; r < b->m; r++) {
      if (b->marked[i][r]) {
        av_grid_mark(b->need, i, r, "idle");
        b->marked[i][r] = false;
      }
    }
  }
}

// Does process i's remaining need fit in the work vector?
static bool fits(Banker *b, int i) {
  for (int r = 0; r < b->m; r++) {
    int need = av_grid_get(b->need, i, r);
    int work = av_grid_value(b->available, WORK, r);
    if (need > work) {
      mark(b, i, r, "frontier");  // short of this resource, for now
      return false;
    }
  }
  return true;
}

// Hand `amounts` to process i (sign 1) or take them back (sign -1).
static void move(Banker *b, int i, const int *amounts, int sign) {
  for (int r = 0; r < b->m; r++) {
    int delta = sign * amounts[r];
    if (delta == 0) continue;
    av_grid_set(b->available, AVAILABLE, r, av_grid_value(b->available, AVAILABLE, r) - delta);
    av_grid_set(b->allocation, i, r, av_grid_value(b->allocation, i, r) + delta);
    av_grid_set(b->need, i, r, av_grid_value(b->need, i, r) - delta);
  }
}

// Look for an order in which every process can finish. Work starts as what is available;
// a process whose need fits in it can finish, and then its allocation joins the work.
static bool is_safe(Banker *b) {
  clear_marks(b);
  while (!av_queue_empty(b->sequence)) av_queue_pop(b->sequence);
  for (int r = 0; r < b->m; r++) av_grid_set(b->available, WORK, r, av_grid_value(b->available, AVAILABLE, r));
  bool *finished = AV_NEW(bool, b->n > 0 ? b->n : 1);
  int count = 0;
  bool progress = true;
  while (progress) {
    progress = false;
    for (int i = 0; i < b->n; i++) {
      if (finished[i] || !fits(b, i)) continue;
      for (int r = 0; r < b->m; r++) {
        int work = av_grid_value(b->available, WORK, r);
        int held = av_grid_get(b->allocation, i, r);
        av_grid_set(b->available, WORK, r, work + held);  // P_i finishes and releases everything
        mark(b, i, r, "done");
      }
      finished[i] = true;
      av_queue_push(b->sequence, i);
      count++;
      progress = true;
    }
  }
  return count == b->n;
}

// Process i asks for `amounts`. Grant it only if it stays within i's claim, is available
// now, and leaves the system in a safe state.
static bool request(Banker *b, int i, const int *amounts) {
  const char *name = b->processes[i];
  for (int r = 0; r < b->m; r++) {
    if (amounts[r] > av_grid_value(b->need, i, r)) {
      av_notef(b->t, "%s asks for more than its maximum claim: an error, refused", name);
      return false;
    }
  }
  for (int r = 0; r < b->m; r++) {
    if (amounts[r] > av_grid_value(b->available, AVAILABLE, r)) {
      av_notef(b->t, "Not enough is available now: %s must wait", name);
      return false;
    }
  }
  move(b, i, amounts, 1);  // pretend to grant it
  if (is_safe(b)) {
    av_notef(b->t, "Still safe: %s's request is granted", name);
    return true;
  }
  av_notef(b->t, "No safe order would remain: %s must wait, and the request is rolled back", name);
  move(b, i, amounts, -1);
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Can finish");
  av_legend(t, "frontier", "Short");
  av_legend(t, "target", "Granted");
  av_legend(t, "rejected", "Refused");
  AvGrid *allocation = av_grid(t, "allocation", av_get(input, "allocation"));
  AvGrid *maximum = av_grid(t, "max", av_get(input, "max"));
  const char **processes = av_as_strs(av_get(av_get(input, "allocation"), "row_labels"));
  const char **resources = av_as_strs(av_get(av_get(input, "allocation"), "col_labels"));
  Banker banker = new_banker(t, allocation, maximum, av_as_ints(av_get(input, "available")), processes, resources);
  const AvJson *requests = av_get(input, "requests");
  const int request_count = av_len(requests);
  const char **rows = AV_NEW(const char *, request_count > 0 ? request_count : 1);
  for (int k = 0; k < request_count; k++) rows[k] = processes[av_at_int(av_at(requests, k), 0)];
  AvGrid *table = av_table(t, "requests", rows, request_count, resources, banker.m);
  for (int k = 0; k < request_count; k++) {
    const int *amounts = av_as_ints(av_at(av_at(requests, k), 1));
    for (int r = 0; r < banker.m; r++) av_grid_set(table, k, r, amounts[r]);
  }

  if (is_safe(&banker)) {
    av_note(t, "The starting state is safe");
  } else {
    av_note(t, "The starting state is not safe: no order lets every process finish");
  }
  for (int k = 0; k < request_count; k++) {
    int process = (int)av_at_int(av_at(requests, k), 0);
    const int *amounts = av_as_ints(av_at(av_at(requests, k), 1));
    for (int r = 0; r < banker.m; r++) av_grid_mark(table, k, r, "active");
    bool granted = request(&banker, process, amounts);
    for (int r = 0; r < banker.m; r++) av_grid_mark(table, k, r, granted ? "target" : "rejected");
  }
}

ALGOVIZ_TOPIC("systems/bankers-algorithm", run);
