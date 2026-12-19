// Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//
// Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
// neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise it
// walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the cluster catch
// walkers before they can reach the fjords between the branches, so the tips grow fastest.
#include "algoviz/topic.h"

typedef struct {
  int r;
  int c;
} Cell;
typedef AV_VEC(Cell) Cells;

// The cluster: one flag per cell, row by row.
typedef struct {
  bool *cells;
  int rows;
  int cols;
} Cluster;

static const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

// The cells on the edge of the grid, clockwise from the top left corner.
static Cells border(int rows, int cols) {
  Cells cells = {0};
  for (int c = 0; c < cols; c++) av_push(&cells, (Cell){0, c});
  for (int r = 1; r < rows; r++) av_push(&cells, (Cell){r, cols - 1});
  if (rows > 1) {
    for (int c = cols - 2; c >= 0; c--) av_push(&cells, (Cell){rows - 1, c});
  }
  if (cols > 1) {
    for (int r = rows - 2; r > 0; r--) av_push(&cells, (Cell){r, 0});
  }
  return cells;
}

// Whether a cell next to (r, c) belongs to the cluster.
static bool touches(const Cluster *stuck, int r, int c) {
  for (int s = 0; s < 4; s++) {
    const int rr = r + STEPS[s][0];
    const int cc = c + STEPS[s][1];
    if (0 <= rr && rr < stuck->rows && 0 <= cc && cc < stuck->cols && stuck->cells[rr * stuck->cols + cc]) {
      return true;
    }
  }
  return false;
}

// Follow one walker from `start`. Returns whether it stuck; if so, where (*end) and the steps it took (*steps_out).
static bool walk(AvGrid *grid, const Cluster *stuck, Cell start, double stickiness, AvPrng *prng, Cell *end,
                 int *steps_out) {
  int r = start.r;
  int c = start.c;
  int steps = 0;
  av_grid_mark(grid, r, c, "active");
  while (true) {
    if (touches(stuck, r, c) && (stickiness >= 1.0 || av_prng_next_double(prng) < stickiness)) {
      *end = (Cell){r, c};
      *steps_out = steps;
      return true;
    }
    const int *step = STEPS[av_prng_next_int(prng, 4)];
    steps++;
    const int rr = r + step[0];
    const int cc = c + step[1];
    if (0 <= rr && rr < av_grid_rows(grid) && 0 <= cc && cc < av_grid_cols(grid) &&
        stuck->cells[rr * stuck->cols + cc]) {
      continue;  // the cluster is solid: the walker stays where it is
    }
    av_grid_mark(grid, r, c, "idle");
    r = rr;
    c = cc;
    if (!(0 <= r && r < av_grid_rows(grid) && 0 <= c && c < av_grid_cols(grid))) {
      return false;
    }
    av_grid_mark(grid, r, c, "active");
  }
}

// Grow the cluster from the seeds, releasing walkers from random cells of `release`, until `particles` walkers
// have stuck or one sticks on a release cell. Only the first `detailed` walkers are followed step by step; after
// that only where each one sticks is shown.
static Cluster aggregate(AvGrid *grid, AvTracer *t, const Cells *seeds, const Cells *release, int particles,
                         double stickiness, int detailed, AvPrng *prng) {
  Cluster stuck = {AV_NEW(bool, av_grid_rows(grid) * av_grid_cols(grid)), av_grid_rows(grid), av_grid_cols(grid)};
  for (int k = 0; k < seeds->len; k++) {
    const int r = seeds->items[k].r;
    const int c = seeds->items[k].c;
    stuck.cells[r * stuck.cols + c] = true;
    av_grid_mark(grid, r, c, "pivot");
  }
  int released = 0;
  int count = 0;
  while (count < particles) {
    if (released == detailed) {
      av_note(t, "From here on only where each walker sticks is shown; the walks themselves are skipped.");
    }
    if (released >= detailed) {
      av_pause(t);
    }
    released++;
    const Cell start = release->items[av_prng_next_int(prng, release->len)];
    Cell end;
    int steps = 0;
    if (!walk(grid, &stuck, start, stickiness, prng, &end, &steps)) {  // lost off the edge
      av_set(t, "walkers released", av_int(released));  // not shown while paused
      av_resume(t);
      continue;
    }
    av_resume(t);
    av_set(t, "walkers released", av_int(released));
    const int r = end.r;
    const int c = end.c;
    stuck.cells[r * stuck.cols + c] = true;
    count++;
    av_grid_set(grid, r, c, count);
    av_grid_mark(grid, r, c, "done");
    av_set(t, "stuck", av_int(count));
    av_set(t, "steps", av_int(steps));
    bool on_release = false;
    for (int k = 0; k < release->len; k++) {
      if (release->items[k].r == r && release->items[k].c == c) on_release = true;
    }
    if (on_release) {
      av_note(t, "The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.");
      break;
    }
  }
  return stuck;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Seed");
  av_legend(t, "done", "Stuck: part of the cluster");
  av_legend(t, "active", "Walker");
  const int rows = (int)av_get_int(input, "rows");
  const int cols = (int)av_get_int(input, "cols");
  AvJson *spec = av_json_object();
  AvJson *cells = av_json_put(spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, cols + 1);
  memset(line, '.', (size_t)cols);
  for (int r = 0; r < rows; r++) {
    av_json_push(cells, av_str(line));
  }
  AvGrid *grid = av_grid(t, "world", spec);
  Cells seeds = {0};
  Cells release = {0};
  if (strcmp(av_get_str(input, "seed"), "centre") == 0) {  // walkers start anywhere on the edge
    av_push(&seeds, (Cell){rows / 2, cols / 2});
    release = border(rows, cols);
  } else {  // the bottom row, like frost growing on a window ledge; walkers start on the top row
    for (int c = 0; c < cols; c++) {
      av_push(&seeds, (Cell){rows - 1, c});
      av_push(&release, (Cell){0, c});
    }
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "random"));
  aggregate(grid, t, &seeds, &release, (int)av_get_int(input, "particles"), av_get_real(input, "stickiness"),
            (int)av_get_int(input, "detailed"), &prng);
}

ALGOVIZ_TOPIC("simulation/diffusion-limited-aggregation", run);
