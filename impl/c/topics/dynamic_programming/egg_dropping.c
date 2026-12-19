// Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break.
#include "algoviz/topic.h"

// Words for the floors from low to high that are still to be tested.
static const char *span(int low, int high) {
  if (low > high) {
    return "nothing is left to test";
  }
  if (low == high) {
    return av_format("floor %d is left to test", low);
  }
  return av_format("floors %d to %d are left to test", low, high);
}

// Return the fewest drops that are always enough, however the eggs land, with this many eggs and floors.
static int egg_drop(int eggs, int floors, AvTracer *t) {
  const char **row_labels = AV_NEW(const char *, eggs);
  row_labels[0] = "1 egg";
  for (int e = 2; e <= eggs; e++) {
    row_labels[e - 1] = av_format("%d eggs", e);
  }
  const char **col_labels = AV_NEW(const char *, floors + 1);
  for (int f = 0; f <= floors; f++) {
    col_labels[f] = av_format("%d", f);
  }
  AvGrid *drops = av_table(t, "drops", row_labels, eggs, col_labels, floors + 1);
  // drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
  const int width = floors + 1;
  int *first = AV_NEW(int, eggs * width);
  // first[(e - 1) * width + f]: the floor that strategy drops from first
  for (int e = 1; e <= eggs; e++) {
    av_grid_set(drops, e - 1, 0, 0);  // no floors to test: no drops
  }
  for (int f = 1; f <= floors; f++) {
    av_grid_set(drops, 0, f, f);  // one egg: try every floor from the bottom up
    first[f] = 1;
  }

  for (int e = 2; e <= eggs; e++) {
    for (int f = 1; f <= floors; f++) {
      int best = -1;
      for (int x = 1; x <= f; x++) {  // drop from floor x of the f
        int breaks = av_grid_get(drops, e - 2, x - 1);    // it breaks: the x - 1 floors below remain, with one egg fewer
        int survives = av_grid_get(drops, e - 1, f - x);  // it survives: the f - x floors above remain
        int worst = 1 + (breaks > survives ? breaks : survives);
        if (best == -1 || worst < best) {
          best = worst;
          first[(e - 1) * width + f] = x;
        }
      }
      av_grid_set(drops, e - 1, f, best);
    }
  }
  int fewest = av_grid_value(drops, eggs - 1, floors);
  av_set(t, "fewest drops", av_int(fewest));

  // Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
  int eggs_left = eggs;
  int floors_left = floors;
  int safe = 0;  // floors safe + 1 to safe + floors_left are still in question
  while (floors_left > 0) {
    int x = first[(eggs_left - 1) * width + floors_left];
    av_grid_mark(drops, eggs_left - 1, floors_left, "path");
    int floor = safe + x;
    if (eggs_left > 1 && av_grid_value(drops, eggs_left - 2, x - 1) > av_grid_value(drops, eggs_left - 1, floors_left - x)) {
      av_notef(t, "Drop from floor %d. Worst case: it breaks, and %s with one egg fewer", floor,
               span(safe + 1, floor - 1));
      eggs_left -= 1;
      floors_left = x - 1;
    } else {
      av_notef(t, "Drop from floor %d. Worst case: it survives, and %s", floor, span(floor + 1, safe + floors_left));
      safe = floor;
      floors_left -= x;
    }
  }
  av_grid_mark(drops, eggs_left - 1, floors_left, "path");
  return fewest;
}

static void run(const AvJson *input, AvTracer *t) {
  egg_drop((int)av_get_int(input, "eggs"), (int)av_get_int(input, "floors"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/egg-dropping", run);
