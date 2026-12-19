// Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
// longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
// longest time to come.
#include "algoviz/topic.h"

static const char *const POLICIES[] = {"FIFO", "LRU", "optimal"};
enum { POLICY_COUNT = 3 };

// The next position after `now` at which `page` is referenced, or count if never.
static int next_use(const int *references, int count, int now, int page) {
  for (int i = now + 1; i < count; i++) {
    if (references[i] == page) return i;
  }
  return count;
}

// The frame whose page is evicted. Every frame is full.
static int victim(const char *policy, const int *references, int count, int now, const int *pages, int frame_count,
                  const int *last_used, AvQueue *order, AvTracer *t) {
  if (strcmp(policy, "FIFO") == 0) {
    int oldest = av_queue_pop(order);
    int frame = 0;
    while (pages[frame] != oldest) frame++;
    return frame;
  }
  if (strcmp(policy, "LRU") == 0) {
    int frame = 0;
    for (int f = 1; f < frame_count; f++) {
      if (last_used[f] < last_used[frame]) frame = f;
    }
    av_notef(t, "Evict page %d: its last use, at reference %d, is the oldest", pages[frame], last_used[frame]);
    return frame;
  }
  int frame = 0;
  int farthest = next_use(references, count, now, pages[0]);
  for (int f = 1; f < frame_count; f++) {
    int upcoming = next_use(references, count, now, pages[f]);
    if (upcoming > farthest) {
      frame = f;
      farthest = upcoming;
    }
  }
  if (farthest == count) {
    av_notef(t, "Evict page %d: it is never needed again", pages[frame]);
  } else {
    av_notef(t, "Evict page %d: it is next needed at reference %d, the furthest ahead", pages[frame], farthest);
  }
  return frame;
}

// Serve every reference under one policy. Column i of the table shows the frames after
// reference i, with a fault or a hit marked. Return the number of faults.
static int simulate(const char *policy, const int *references, int count, int frame_count, AvTracer *t) {
  const char **rows = AV_NEW(const char *, frame_count > 0 ? frame_count : 1);
  for (int f = 0; f < frame_count; f++) rows[f] = av_format("frame %d", f);
  const char **columns = AV_NEW(const char *, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) columns[i] = av_format("%d", references[i]);
  AvGrid *table = av_table(t, policy, rows, frame_count, columns, count);
  AvQueue *order = NULL;  // pages in the order they were loaded
  if (strcmp(policy, "FIFO") == 0) order = av_queue(t, "FIFO queue", NULL);
  int *pages = AV_NEW(int, frame_count > 0 ? frame_count : 1);  // the page in each frame, or -1 for an empty frame
  for (int f = 0; f < frame_count; f++) pages[f] = -1;
  int *last_used = AV_NEW(int, frame_count > 0 ? frame_count : 1);  // for LRU: when each frame's page was last referenced
  int faults = 0;
  for (int now = 0; now < count; now++) {
    int page = references[now];
    int frame = -1;
    for (int f = 0; f < frame_count; f++) {
      if (pages[f] == page) {
        frame = f;
        break;
      }
    }
    bool hit = frame >= 0;
    if (!hit) {
      faults++;
      av_set(t, av_format("%s faults", policy), av_int(faults));
      for (int f = 0; f < frame_count; f++) {
        if (pages[f] < 0) {
          frame = f;  // an empty frame needs no eviction
          break;
        }
      }
      if (frame < 0) {
        frame = victim(policy, references, count, now, pages, frame_count, last_used, order, t);
      }
      pages[frame] = page;
      if (order) av_queue_push(order, page);
    }
    last_used[frame] = now;

    for (int f = 0; f < frame_count; f++) {  // draw this step's column
      if (pages[f] >= 0) av_grid_set(table, f, now, pages[f]);
    }
    av_grid_mark(table, frame, now, hit ? "target" : "frontier");  // a hit finds its page; a fault brings one in
  }
  return faults;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Fault");
  av_legend(t, "target", "Hit");
  const int *references = av_as_ints(av_get(input, "references"));
  const int count = av_len(av_get(input, "references"));
  int frames = (int)av_get_int(input, "frames");
  for (int p = 0; p < POLICY_COUNT; p++) {
    simulate(POLICIES[p], references, count, frames, t);
  }
}

ALGOVIZ_TOPIC("systems/page-replacement", run);
