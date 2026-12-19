// Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//
// Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
// of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
#include <stdbool.h>
#include <string.h>

#include "algoviz/topic.h"

static const char *const HEADINGS[] = {"up", "right", "down", "left"};
static const int DR[4] = {-1, 0, 1, 0};  // a step in each heading, in the same order
static const int DC[4] = {0, 1, 0, -1};

static const char *colour(bool black) { return black ? "done" : "idle"; }

// After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn.
static int catch_up(AvGrid *board, AvTracer *t, const bool *black, bool *shown, int shown_ant, int ant, int heading,
                    int step) {
  for (int cell = 0; cell < av_grid_size(board); cell++) {
    if (cell != ant && (black[cell] != shown[cell] || cell == shown_ant)) {
      av_grid_mark_cell(board, cell, colour(black[cell]));
      shown[cell] = black[cell];
    }
  }
  if (ant >= 0) {
    av_grid_mark_cell(board, ant, "active");
    av_set(t, "heading", av_str(HEADINGS[heading]));
  }
  av_set(t, "step", av_int(step));
  return ant;
}

// Move the ant `steps` times, or until it walks off the board. Returns the number of steps taken.
// The first `detailed_steps` steps are shown one by one; after that the board is shown every
// `show_every` steps.
static int langtons_ant(AvGrid *board, AvTracer *t, bool *black, int r, int c, int heading, int steps,
                        int detailed_steps, int show_every) {
  const int rows = av_grid_rows(board);
  const int cols = av_grid_cols(board);
  const int size = av_grid_size(board);
  av_grid_mark(board, r, c, "active");
  av_set(t, "heading", av_str(HEADINGS[heading]));
  bool *shown = AV_NEW(bool, size > 0 ? size : 1);  // what is on screen, which lags behind while recording is paused
  memcpy(shown, black, (size_t)size * sizeof(bool));
  int shown_ant = -1;
  bool paused = false;
  int step = 0;
  while (step < steps) {
    if (step == detailed_steps) {
      av_notef(t, "Skipping ahead: from here on the board is shown every %d steps.", show_every);
      av_pause(t);
      paused = true;
      memcpy(shown, black, (size_t)size * sizeof(bool));
      shown_ant = av_grid_cell(board, r, c);
    }
    const int cell = av_grid_cell(board, r, c);
    if (black[cell]) {
      heading = (heading + 3) % 4;  // on black, turn left
    } else {
      heading = (heading + 1) % 4;  // on white, turn right
    }
    black[cell] = !black[cell];  // flip the cell
    av_grid_mark(board, r, c, colour(black[cell]));
    r += DR[heading];  // and step forward
    c += DC[heading];
    step++;
    if (r < 0 || r >= rows || c < 0 || c >= cols) {
      break;
    }
    av_grid_mark(board, r, c, "active");
    av_set(t, "heading", av_str(HEADINGS[heading]));
    av_set(t, "step", av_int(step));
    if (paused && step % show_every == 0 && step < steps) {
      av_resume(t);
      shown_ant = catch_up(board, t, black, shown, shown_ant, av_grid_cell(board, r, c), heading, step);
      av_pause(t);
    }
  }
  const bool on_board = r >= 0 && r < rows && c >= 0 && c < cols;
  if (paused) {
    av_resume(t);
    catch_up(board, t, black, shown, shown_ant, on_board ? av_grid_cell(board, r, c) : -1, heading, step);
  } else if (!on_board) {
    av_set(t, "step", av_int(step));
  }
  if (!on_board) {
    av_notef(t, "The ant has walked off the board after %d steps.", step);
  }
  return step;
}

static int heading_index(const char *name) {
  for (int k = 0; k < 4; k++) {
    if (strcmp(HEADINGS[k], name) == 0) {
      return k;
    }
  }
  return 0;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *board = av_grid(t, "board", av_get(input, "board"));
  AV_VEC(bool) black = {0};
  const AvJson *lines = av_get(av_get(input, "board"), "cells");
  for (int k = 0; k < av_len(lines); k++) {
    for (const char *ch = av_at_str(lines, k); *ch != '\0'; ch++) {
      av_push(&black, *ch == 'B');
    }
  }
  if (black.len < av_grid_size(board)) av_fail("the board has fewer cells than its grid");
  for (int cell = 0; cell < av_grid_size(board); cell++) {
    if (black.items[cell]) {
      av_grid_mark_cell(board, cell, "done");
    }
  }
  const AvJson *ant = av_get(input, "ant");
  const int r = (int)av_at_int(ant, 0);
  const int c = (int)av_at_int(ant, 1);
  langtons_ant(board, t, black.items, r, c, heading_index(av_get_str(input, "heading")),
               (int)av_get_int(input, "steps"), (int)av_get_int(input, "detailed_steps"),
               (int)av_get_int(input, "show_every"));
}

ALGOVIZ_TOPIC("simulation/langtons-ant", run);
