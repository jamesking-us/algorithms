// Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//
// Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
#include "algoviz/topic.h"

// Up, right, down, left: the order every grid in this project uses.
static const int kSteps[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

typedef struct {
  int r;
  int c;
} Cell;

typedef AV_VEC(Cell) Cells;

typedef struct {
  AvText **rows;  // rows[r] is row r of the grid, one letter per cell
  int nrows;
  AvText *word;
  AvTracer *t;
  bool *on_path;  // on_path[r * cols + c]
  int cols;
  Cells path;
} WordSearch;

// Can the path go on from cell (r, c) and spell the word from letter i on?
static bool search(WordSearch *ws, int r, int c, int i) {
  if (!av_text_equal(ws->rows[r], c, ws->word, i)) return false;
  av_enter_with(ws->t, "search", {"row", av_int(r)}, {"col", av_int(c)}, {"i", av_int(i)});
  ws->on_path[r * ws->cols + c] = true;  // mark: this cell is in use
  av_push(&ws->path, (Cell){r, c});
  av_text_mark(ws->rows[r], c, "path");
  av_text_mark(ws->word, i, "path");
  if (i + 1 == av_text_size(ws->word)) {
    av_exit(ws->t);
    return true;
  }
  for (int s = 0; s < 4; s++) {
    const int nr = r + kSteps[s][0];
    const int nc = c + kSteps[s][1];
    if (nr >= 0 && nr < ws->nrows && nc >= 0 && nc < av_text_size(ws->rows[nr]) && !ws->on_path[nr * ws->cols + nc]) {
      if (search(ws, nr, nc, i + 1)) {
        av_exit(ws->t);
        return true;
      }
    }
  }
  ws->on_path[r * ws->cols + c] = false;  // unmark: a different path may use this cell
  ws->path.len--;
  av_text_mark(ws->rows[r], c, "idle");
  av_text_mark(ws->word, i, "idle");
  av_exit(ws->t);
  return false;
}

// Try every cell as the start. Return the cells of the first path that spells the word, or nothing.
static Cells find(WordSearch *ws) {
  for (int r = 0; r < ws->nrows; r++) {
    for (int c = 0; c < av_text_size(ws->rows[r]); c++) {
      if (search(ws, r, c, 0)) return ws->path;
    }
  }
  return (Cells){0};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "On the path");
  const AvJson *grid = av_get(input, "grid");
  const int nrows = av_len(grid);
  AvText **rows = AV_NEW(AvText *, nrows);
  for (int r = 0; r < nrows; r++) {
    rows[r] = av_text(t, av_format("row %d", r), av_at_str(grid, r));
  }
  for (int r = 1; r < nrows; r++) {
    av_text_align(rows[r], rows[0], 0);  // draw the rows one under another, as a grid
  }
  AvText *word = av_text(t, "word", av_get_str(input, "word"));
  const int cols = av_text_size(rows[0]);
  WordSearch ws = {rows, nrows, word, t, AV_NEW(bool, nrows * cols), cols, {0}};
  if (find(&ws).len == 0) {
    av_notef(t, "No path of neighbouring cells spells %s", av_get_str(input, "word"));
  }
}

ALGOVIZ_TOPIC("recursion/word-search", run);
