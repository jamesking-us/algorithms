// Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
// order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
// elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.
#include "algoviz/topic.h"

enum { POLICIES = 4 };
static const char *const policies[POLICIES] = {"FCFS", "SSTF", "SCAN", "C-SCAN"};
enum { UP = 1, DOWN = -1, EITHER = 0 };

// The waiting request closest to the head, looking only up, only down or either way.
// Ties go to the request that came first. -1 if there is none.
static int nearest(AvArray *queue, const bool *served, int head, int direction) {
  int best = -1;
  int best_distance = 0;
  for (int i = 0; i < av_array_size(queue); i++) {
    if (served[i]) continue;
    const int cylinder = av_array_get(queue, i);
    if ((direction == UP && cylinder < head) || (direction == DOWN && cylinder > head)) continue;
    const int distance = abs(cylinder - head);
    if (best < 0 || distance < best_distance) {
      best = i;
      best_distance = distance;
    }
  }
  return best;
}

// Serve every request under one policy, plotting the head's cylinder against the distance it
// has travelled. Return the total seek distance.
static int serve(const char *policy, AvArray *queue, int cylinders, int start, int direction, AvPlot *chart,
                 AvTracer *t) {
  const int n = av_array_size(queue);
  bool *served = AV_NEW(bool, n);
  int head = start;
  int moved = 0;
  av_plot_add(chart, policy, moved, head);
  int left = n;
  int fcfs_next = 0;
  while (left > 0) {
    int k;
    if (strcmp(policy, "FCFS") == 0) {
      k = fcfs_next;
      av_array_get(queue, k);
      fcfs_next++;
    } else if (strcmp(policy, "SSTF") == 0) {
      k = nearest(queue, served, head, EITHER);
    } else {
      k = nearest(queue, served, head, direction);
    }
    if (k < 0) {
      // Nothing is left ahead: run on to the edge of the disk.
      const int edge = direction == UP ? cylinders - 1 : 0;
      moved += abs(edge - head);
      head = edge;
      av_plot_add(chart, policy, moved, head);
      if (strcmp(policy, "SCAN") == 0) {
        av_notef(t, "SCAN: no request left ahead, so the head runs on to cylinder %d and turns round", edge);
        direction = -direction;
      } else {
        const int other = direction == UP ? 0 : cylinders - 1;
        av_notef(t, "C-SCAN: the head runs on to cylinder %d and returns to cylinder %d without serving", edge, other);
        moved += abs(other - head);
        head = other;
        av_plot_add(chart, policy, moved, head);
      }
      continue;
    }
    const int cylinder = av_array_peek(queue, k);
    moved += abs(cylinder - head);
    head = cylinder;
    served[k] = true;
    left--;
    av_array_mark(queue, k, "done");
    av_plot_add(chart, policy, moved, head);
  }
  av_set(t, av_format("%s seek", policy), av_int(moved));
  return moved;
}

// Run the four policies on the same queue. Return each one's total seek distance.
static int *compare(const int *requests, int n, int cylinders, int start, int direction, AvTracer *t) {
  AvArray *queue = av_array(t, "requests", requests, n);
  AvPlot *chart = av_plot(t, "head", policies, POLICIES, "distance travelled", "cylinder");
  static const char *const explanations[POLICIES] = {
      "First come, first served: the requests in the order they came",
      "Shortest seek time first: always the nearest request, in either direction",
      "SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
      "C-SCAN: serve in one direction only; from the end, return to the other end without serving",
  };
  int *seeks = AV_NEW(int, POLICIES);
  for (int p = 0; p < POLICIES; p++) {
    if (p > 0) {
      for (int i = 0; i < av_array_size(queue); i++) av_array_mark(queue, i, "idle");  // every request waits again
    }
    av_note(t, explanations[p]);
    seeks[p] = serve(policies[p], queue, cylinders, start, direction, chart, t);
  }
  return seeks;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Served");
  const int direction = strcmp(av_get_str(input, "direction"), "up") == 0 ? UP : DOWN;
  const AvJson *requests = av_get(input, "requests");
  compare(av_as_ints(requests), av_len(requests), (int)av_get_int(input, "cylinders"), (int)av_get_int(input, "head"),
          direction, t);
}

ALGOVIZ_TOPIC("systems/elevator-disk-scheduling", run);
