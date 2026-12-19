// Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//
// A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
// pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
// into does not depend on the order in which unstable cells topple: that is what "abelian" means.
#include "algoviz/topic.h"

static const char *const SHADES[4] = {"idle", "tree", "done", "frontier"};  // 0, 1, 2 and 3 grains; four or more is unstable
static const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

static const char *shade(int height) { return height < 4 ? SHADES[height] : "path"; }

// Write a cell's new height, coloured by how many grains it holds.
static void place(AvGrid *pile, int r, int c, int height) {
  av_grid_set(pile, r, c, height);
  av_grid_mark(pile, r, c, shade(height));
}

// Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings; adds the grains lost to *lost.
static int add_grain(AvGrid *pile, AvQueue *unstable, int r, int c, int *lost) {
  int height = av_grid_value(pile, r, c) + 1;
  place(pile, r, c, height);
  if (height == 4) {
    av_queue_push(unstable, av_grid_cell(pile, r, c));
  }
  int topplings = 0;
  while (!av_queue_empty(unstable)) {
    const int cell = av_queue_pop(unstable);
    r = av_grid_row(pile, cell);
    c = av_grid_col(pile, cell);
    height = av_grid_value(pile, r, c) - 4;
    place(pile, r, c, height);
    topplings++;
    for (int s = 0; s < 4; s++) {
      const int nr = r + STEPS[s][0];
      const int nc = c + STEPS[s][1];
      if (nr < 0 || nr >= av_grid_rows(pile) || nc < 0 || nc >= av_grid_cols(pile)) {
        (*lost)++;  // over the edge: this grain leaves the pile
        continue;
      }
      const int grown = av_grid_value(pile, nr, nc) + 1;
      place(pile, nr, nc, grown);
      if (grown == 4) {
        av_queue_push(unstable, av_grid_cell(pile, nr, nc));
      }
    }
    if (height >= 4) {
      av_queue_push(unstable, cell);  // it still holds four or more: it topples again later
    }
  }
  return topplings;
}

static void heights(const AvGrid *pile, int *out) {
  for (int r = 0; r < av_grid_rows(pile); r++) {
    for (int c = 0; c < av_grid_cols(pile); c++) {
      out[r * av_grid_cols(pile) + c] = av_grid_value(pile, r, c);
    }
  }
}

typedef struct {
  int grain;
  int topplings;
} Avalanche;

// Drop `grains` grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
//
// The first `detailed` grains are shown toppling by toppling. After that the pile is shown
// every `show_every` grains: only the cells that changed are redrawn.
static int sandpile(AvGrid *pile, AvQueue *unstable, AvPlot *chart, AvTracer *t, int grains, AvPrng *prng,
                    int detailed, int show_every) {
  for (int r = 0; r < av_grid_rows(pile); r++) {
    for (int c = 0; c < av_grid_cols(pile); c++) {
      if (av_grid_value(pile, r, c) > 0) {
        av_grid_mark(pile, r, c, shade(av_grid_value(pile, r, c)));
      }
    }
  }
  const int cols = av_grid_cols(pile);
  int *shown = AV_NEW(int, av_grid_size(pile));  // what the picture shows while recording is paused
  AV_VEC(Avalanche) avalanches = {0};             // (grain, topplings), charted when the pile is next shown
  int lost = 0;
  for (int grain = 1; grain <= grains; grain++) {
    if (grain == detailed + 1) {
      av_notef(t, "Skipping ahead: from here on the pile is shown every %d grains.", show_every);
      heights(pile, shown);
      av_pause(t);
    }
    int r = av_grid_rows(pile) / 2;
    int c = av_grid_cols(pile) / 2;
    if (prng != NULL) {
      r = av_prng_next_int(prng, av_grid_rows(pile));
      c = av_prng_next_int(prng, av_grid_cols(pile));
    }
    const int topplings = add_grain(pile, unstable, r, c, &lost);
    if (topplings > 0) {
      av_push(&avalanches, (Avalanche){grain, topplings});
    }
    if (grain > detailed) {
      if (grain % show_every != 0 && grain != grains) {
        continue;
      }
      av_resume(t);
      for (int rr = 0; rr < av_grid_rows(pile); rr++) {
        for (int cc = 0; cc < cols; cc++) {
          if (av_grid_value(pile, rr, cc) != shown[rr * cols + cc]) {
            place(pile, rr, cc, av_grid_value(pile, rr, cc));
          }
        }
      }
      heights(pile, shown);
    }
    for (int k = 0; k < avalanches.len; k++) {
      av_plot_add(chart, "topplings", avalanches.items[k].grain, avalanches.items[k].topplings);
    }
    avalanches.len = 0;
    av_set(t, "grains dropped", av_int(grain));
    av_set(t, "topplings", av_int(topplings));
    av_set(t, "grains lost", av_int(lost));
    if (grain > detailed) {
      av_pause(t);
    }
  }
  av_resume(t);
  return lost;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "1 grain");
  av_legend(t, "done", "2 grains");
  av_legend(t, "frontier", "3 grains");
  av_legend(t, "path", "Unstable: 4 or more");
  const int n = (int)av_get_int(input, "size");
  AvPrng prng_value = av_prng(0);
  AvPrng *prng = NULL;
  if (av_has(input, "seed")) {
    prng_value = av_prng((uint64_t)av_get_int(input, "seed"));
    prng = &prng_value;
  }
  const bool random_start = av_has(input, "start") && strcmp(av_get_str(input, "start"), "random") == 0;
  AvJson *spec = av_json_object();
  AvJson *start = av_json_put(spec, "values", av_json(av_json_array()));
  int *row = AV_NEW(int, n);
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      row[c] = random_start ? av_prng_next_int(prng, 4) : 0;
    }
    av_json_push(start, av_int_list(row, n));
  }
  AvGrid *pile = av_grid(t, "pile", spec);
  AvQueue *unstable = av_queue(t, "unstable", "pile");
  const char *series[] = {"topplings"};
  AvPlot *chart = av_plot(t, "avalanches", series, 1, "grain", "topplings");
  const bool random_drops = strcmp(av_get_str(input, "drop"), "random") == 0;
  sandpile(pile, unstable, chart, t, (int)av_get_int(input, "grains"), random_drops ? prng : NULL,
           (int)av_get_int(input, "detailed"), (int)av_get_int(input, "show_every"));
}

ALGOVIZ_TOPIC("simulation/abelian-sandpile", run);
