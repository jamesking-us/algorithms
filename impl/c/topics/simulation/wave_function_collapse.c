// Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//
// Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
// undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random in
// proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some remaining tile of
// the changed cell allows next to it, and every cell that loses a tile passes the change on. If a cell is left
// with no tile at all, that is a contradiction: start again.
#include "algoviz/topic.h"

static const char *const TILE_STATES[6] = {"tree", "frontier", "done", "rejected", "pivot", "visited"};
static const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

// One bit per tile still possible in each cell, row by row.
typedef struct {
  int *cells;
  int rows;
  int cols;
} Options;

#define OPT(o, r, c) ((o)->cells[(r) * (o)->cols + (c)])

typedef struct {
  int r;
  int c;
} Cell;

// The number of tiles in a set of options.
static int count(int options) {
  int k = 0;
  while (options != 0) {
    k += options & 1;
    options >>= 1;
  }
  return k;
}

// The highest tile in a set of options: the only one, for a decided cell.
static int highest(int options) {
  int tile = -1;
  while (options != 0) {
    tile++;
    options >>= 1;
  }
  return tile;
}

// One of the options, at random in proportion to its weight.
static int choose(int options, const int *weights, int tiles, AvPrng *prng) {
  int total = 0;
  for (int tile = 0; tile < tiles; tile++) {
    if ((options >> tile & 1) != 0) {
      total += weights[tile];
    }
  }
  int x = av_prng_next_int(prng, total);
  for (int tile = 0; tile < tiles; tile++) {
    if ((options >> tile & 1) != 0) {
      if (x < weights[tile]) {
        return tile;
      }
      x -= weights[tile];
    }
  }
  av_fail("unreachable");
}

// An undecided cell with the fewest options, at random among the ties; false when every cell is decided.
static bool lowest(const Options *possible, AvPrng *prng, Cell *out) {
  int best = 0;
  AV_VEC(Cell) ties = {0};
  for (int r = 0; r < possible->rows; r++) {
    for (int c = 0; c < possible->cols; c++) {
      const int k = count(OPT(possible, r, c));
      if (k > 1 && (ties.len == 0 || k < best)) {
        best = k;
        ties.len = 0;
        av_push(&ties, (Cell){r, c});
      } else if (k > 1 && k == best) {
        av_push(&ties, (Cell){r, c});
      }
    }
  }
  if (ties.len == 0) {
    return false;
  }
  *out = ties.items[av_prng_next_int(prng, ties.len)];
  return true;
}

// Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's.
static void show(AvGrid *world, int r, int c, int options) {
  const int k = count(options);
  av_grid_set(world, r, c, k);
  if (k == 1) {
    av_grid_mark(world, r, c, TILE_STATES[highest(options)]);
  } else if (k == 0) {
    av_grid_mark(world, r, c, "path");
  }
}

// Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction.
static bool propagate(AvGrid *world, Options *possible, const int *allowed, int tiles, int r, int c) {
  AV_VEC(Cell) stack = {0};
  av_push(&stack, (Cell){r, c});
  while (stack.len > 0) {
    const Cell top = av_pop(&stack);
    r = top.r;
    c = top.c;
    int support = 0;  // every tile that some remaining tile of (r, c) allows next to it
    for (int tile = 0; tile < tiles; tile++) {
      if ((OPT(possible, r, c) >> tile & 1) != 0) {
        support |= allowed[tile];
      }
    }
    for (int s = 0; s < 4; s++) {
      const int rr = r + STEPS[s][0];
      const int cc = c + STEPS[s][1];
      if (0 <= rr && rr < av_grid_rows(world) && 0 <= cc && cc < av_grid_cols(world)) {
        const int narrowed = OPT(possible, rr, cc) & support;
        if (narrowed != OPT(possible, rr, cc)) {
          OPT(possible, rr, cc) = narrowed;
          show(world, rr, cc, narrowed);
          if (narrowed == 0) {
            return false;
          }
          av_push(&stack, (Cell){rr, cc});
        }
      }
    }
  }
  return true;
}

// Fill the grid; start over after a contradiction. Returns the tile of every cell.
static Options wave_function_collapse(AvGrid *world, AvTracer *t, const int *allowed, const int *weights, int tiles,
                                      AvPrng *prng) {
  const int full = (1 << tiles) - 1;
  Options possible = {AV_NEW(int, av_grid_rows(world) * av_grid_cols(world)), av_grid_rows(world),
                      av_grid_cols(world)};
  for (int k = 0; k < possible.rows * possible.cols; k++) possible.cells[k] = full;
  int attempt = 1;
  av_set(t, "attempt", av_int(attempt));
  while (true) {
    Cell cell;
    if (!lowest(&possible, prng, &cell)) {
      Options result = {AV_NEW(int, possible.rows * possible.cols), possible.rows, possible.cols};
      for (int k = 0; k < possible.rows * possible.cols; k++) {
        result.cells[k] = highest(possible.cells[k]);
      }
      return result;
    }
    const int r = cell.r;
    const int c = cell.c;
    av_grid_mark(world, r, c, "active");
    OPT(&possible, r, c) = 1 << choose(OPT(&possible, r, c), weights, tiles, prng);
    show(world, r, c, OPT(&possible, r, c));
    if (!propagate(world, &possible, allowed, tiles, r, c)) {
      av_note(t,
              "Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid "
              "and start again.");
      for (int rr = 0; rr < av_grid_rows(world); rr++) {
        for (int cc = 0; cc < av_grid_cols(world); cc++) {
          if (OPT(&possible, rr, cc) != full) {
            av_grid_set(world, rr, cc, tiles);
            av_grid_mark(world, rr, cc, "idle");
            OPT(&possible, rr, cc) = full;
          }
        }
      }
      attempt++;
      av_set(t, "attempt", av_int(attempt));
    }
  }
}

static int tile_index(const char *const *tiles, int n, const char *name) {
  for (int k = 0; k < n; k++) {
    if (strcmp(tiles[k], name) == 0) return k;
  }
  av_fail("unknown tile %s", name);
}

static void run(const AvJson *input, AvTracer *t) {
  const char **tiles = av_as_strs(av_get(input, "tiles"));
  const int n = av_len(av_get(input, "tiles"));
  int *allowed = AV_NEW(int, n);  // allowed[a]: the tiles that may sit next to a
  const AvJson *pairs = av_get(input, "neighbours");
  for (int k = 0; k < av_len(pairs); k++) {
    const int a = tile_index(tiles, n, av_at_str(av_at(pairs, k), 0));
    const int b = tile_index(tiles, n, av_at_str(av_at(pairs, k), 1));
    allowed[a] |= 1 << b;
    allowed[b] |= 1 << a;
  }
  av_legend(t, "active", "Collapsing");
  for (int k = 0; k < n; k++) {
    char *name = av_strdup(tiles[k]);
    if (name[0] != '\0' && 'a' <= name[0] && name[0] <= 'z') {
      name[0] = (char)(name[0] - 'a' + 'A');
    }
    av_legend(t, TILE_STATES[k], name);
  }
  av_legend(t, "path", "Contradiction: no tile fits");
  AvJson *spec = av_json_object();
  AvJson *rules = av_json_put(spec, "values", av_json(av_json_array()));
  int *row = AV_NEW(int, n);
  for (int a = 0; a < n; a++) {
    for (int b = 0; b < n; b++) {
      row[b] = allowed[a] >> b & 1;
    }
    av_json_push(rules, av_int_list(row, n));
  }
  av_json_put(spec, "row_labels", av_str_list(tiles, n));
  av_json_put(spec, "col_labels", av_str_list(tiles, n));
  // 1: the two tiles may be neighbours
  av_grid(t, "rules", spec);
  const int rows = (int)av_get_int(input, "rows");
  const int cols = (int)av_get_int(input, "cols");
  AvJson *world_spec = av_json_object();
  AvJson *values = av_json_put(world_spec, "values", av_json(av_json_array()));
  int *filled = AV_NEW(int, cols);
  for (int c = 0; c < cols; c++) filled[c] = n;
  for (int r = 0; r < rows; r++) {
    av_json_push(values, av_int_list(filled, cols));
  }
  AvGrid *world = av_grid(t, "world", world_spec);
  const int *weights = av_as_ints(av_get(input, "weights"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  wave_function_collapse(world, t, allowed, weights, av_len(av_get(input, "weights")), &prng);
}

ALGOVIZ_TOPIC("simulation/wave-function-collapse", run);
