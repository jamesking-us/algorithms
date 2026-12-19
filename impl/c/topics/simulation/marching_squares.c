// Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//
// The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
// level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
// bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
// them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
// two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
// the inside corners join through the middle of the cell.
#include "algoviz/topic.h"

typedef enum { TOP, RIGHT, BOTTOM, LEFT } Edge;

// The corner values, (rows + 1) by (cols + 1), row by row.
typedef struct {
  int *v;
  int width;
} Values;

#define VAL(values, r, c) ((values)->v[(r) * (values)->width + (c)])

// Up to two pairs of edges.
typedef struct {
  int count;
  Edge pairs[2][2];
} Pieces;

// The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
// `segments` swaps them when the middle is inside.
static const Pieces CASES[16] = {
    {0, {{0}}},
    {1, {{LEFT, BOTTOM}}},
    {1, {{BOTTOM, RIGHT}}},
    {1, {{LEFT, RIGHT}}},
    {1, {{TOP, RIGHT}}},
    {2, {{LEFT, BOTTOM}, {TOP, RIGHT}}},
    {1, {{TOP, BOTTOM}}},
    {1, {{LEFT, TOP}}},
    {1, {{LEFT, TOP}}},
    {1, {{TOP, BOTTOM}}},
    {2, {{LEFT, TOP}, {BOTTOM, RIGHT}}},
    {1, {{TOP, RIGHT}}},
    {1, {{LEFT, RIGHT}}},
    {1, {{BOTTOM, RIGHT}}},
    {1, {{LEFT, BOTTOM}}},
    {0, {{0}}},
};

// The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1.
static int case_number(const Values *values, int r, int c, double level) {
  int number = 0;
  if (VAL(values, r, c) >= level) number += 8;
  if (VAL(values, r, c + 1) >= level) number += 4;
  if (VAL(values, r + 1, c + 1) >= level) number += 2;
  if (VAL(values, r + 1, c) >= level) number += 1;
  return number;
}

// The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners, which
// cuts off the two outside corners instead.
static const Pieces *segments(const Values *values, int r, int c, int number, double level) {
  if (number == 5 || number == 10) {
    const int middle = VAL(values, r, c) + VAL(values, r, c + 1) + VAL(values, r + 1, c + 1) + VAL(values, r + 1, c);
    if (middle >= 4.0 * level) return &CASES[15 - number];
  }
  return &CASES[number];
}

// Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j) of
// the grid is at x = j, y = rows - i, so the picture is the right way up. Writes x and y to out.
static void crossing(const Values *values, int rows, int r, int c, Edge edge, double level, double *out) {
  int r1 = r, c1 = c, r2 = r + 1, c2 = c;  // the left edge
  if (edge == TOP) {
    r2 = r;
    c2 = c + 1;
  } else if (edge == RIGHT) {
    c1 = c + 1;
    c2 = c + 1;
  } else if (edge == BOTTOM) {
    r1 = r + 1;
    c2 = c + 1;
  }
  const int a = VAL(values, r1, c1);
  const int b = VAL(values, r2, c2);
  const double t = (level - a) / (b - a);
  out[0] = c1 + t * (c2 - c1);
  out[1] = (rows - r1) + t * ((rows - r2) - (rows - r1));
}

// Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces.
static int marching_squares(AvPlane *plane, AvGrid *cases, AvTracer *t, const Values *values, int rows, int cols,
                            double level) {
  int pieces = 0;
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      const double cell[8] = {c, rows - r, c + 1, rows - r, c + 1, rows - r - 1, c, rows - r - 1};
      av_plane_path(plane, "cell", cell, 4, true, "active");
      const int number = case_number(values, r, c, level);
      av_grid_set(cases, r, c, number);
      const Pieces *found = segments(values, r, c, number, level);
      for (int k = 0; k < found->count; k++) {
        pieces++;
        double xy[4];
        crossing(values, rows, r, c, found->pairs[k][0], level, xy);
        crossing(values, rows, r, c, found->pairs[k][1], level, xy + 2);
        av_plane_path(plane, av_format("piece %d", pieces), xy, 2, false, "path");
      }
    }
  }
  av_plane_path(plane, "cell", NULL, 0, false, NULL);
  av_set(t, "pieces", av_int(pieces));
  return pieces;
}

typedef struct {
  const Values *values;
  int rows;
} FieldContext;

static double field(void *context, double x, double y) {
  const FieldContext *f = context;
  return (double)VAL(f->values, f->rows - (int)y, (int)x);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Inside (at or above the level)");
  av_legend(t, "active", "Cell being cased");
  av_legend(t, "path", "Contour");
  const AvJson *list = av_get(input, "values");
  const int rows = av_len(list) - 1;
  const int cols = av_len(av_at(list, 0)) - 1;
  Values values = {AV_NEW(int, (rows + 1) * (cols + 1)), cols + 1};
  for (int i = 0; i <= rows; i++) {
    for (int j = 0; j <= cols; j++) VAL(&values, i, j) = (int)av_at_int(av_at(list, i), j);
  }
  const double level = av_get_real(input, "level");
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(cols));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(rows));
  AvPlane *plane = av_plane(t, "field", spec);
  FieldContext context = {&values, rows};
  av_plane_field(plane, cols + 1, rows + 1, field, &context, false);
  AvInts inside = {0};
  for (int i = 0; i <= rows; i++) {
    for (int j = 0; j <= cols; j++) {
      const int point = av_plane_add_labelled(plane, j, rows - i, av_format("%d", VAL(&values, i, j)), "dot");
      if (VAL(&values, i, j) >= level) av_push(&inside, point);
    }
  }
  av_plane_mark_all(plane, inside.items, inside.len, "done");
  AvJson *grid_spec = av_json_object();
  AvJson *lines = av_json_put(grid_spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, cols + 1);
  memset(line, '.', (size_t)cols);
  for (int r = 0; r < rows; r++) av_json_push(lines, av_str(line));
  AvGrid *cases = av_grid(t, "cases", grid_spec);
  av_set(t, "level", av_real(level));
  marching_squares(plane, cases, t, &values, rows, cols, level);
}

ALGOVIZ_TOPIC("simulation/marching-squares", run);
