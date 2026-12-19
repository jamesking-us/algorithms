// Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
// of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
// cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
// separate reads from a sorted index.
#include <stdlib.h>

#include "algoviz/topic.h"

enum Column { X_BIT, Y_BIT, Z_DIGIT, H_X, H_Y, H_DIGIT };  // columns of the encoding table

typedef struct {
  int x, y;
} Cell;

typedef AV_VEC(Cell) Cells;

typedef struct {
  int lo, hi;
} Run;

typedef AV_VEC(Run) Runs;

// Interleave the bits: x's bits go to the even positions, y's to the odd ones.
static int z_index(int x, int y, int order) {
  int z = 0;
  for (int b = 0; b < order; b++) {
    z |= ((x >> b) & 1) << (2 * b);
    z |= ((y >> b) & 1) << (2 * b + 1);
  }
  return z;
}

// The cell with Z index z: de-interleave the bits.
static Cell z_cell(int z, int order) {
  int x = 0;
  int y = 0;
  for (int b = 0; b < order; b++) {
    x |= ((z >> (2 * b)) & 1) << b;
    y |= ((z >> (2 * b + 1)) & 1) << b;
  }
  return (Cell){x, y};
}

// Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it.
static void rotate_quadrant(int s, int *x, int *y, int rx, int ry) {
  if (ry == 0) {
    if (rx == 1) {
      *x = s - 1 - *x;
      *y = s - 1 - *y;
    }
    const int swap = *x;
    *x = *y;
    *y = swap;
  }
}

// Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
// With a table, each level's bits and digit are shown in its row.
static int hilbert_index(int x, int y, int order, AvGrid *table) {
  const int n = 1 << order;
  int d = 0;
  int level = 0;
  for (int s = n / 2; s > 0; s /= 2) {
    const int rx = (x & s) != 0 ? 1 : 0;
    const int ry = (y & s) != 0 ? 1 : 0;
    const int digit = (3 * rx) ^ ry;  // which quarter of the curve, 0 to 3, the cell is in at this level
    if (table != NULL) {
      av_grid_set(table, level, H_X, rx);
      av_grid_set(table, level, H_Y, ry);
      av_grid_set(table, level, H_DIGIT, digit);
    }
    d += s * s * digit;
    rotate_quadrant(n, &x, &y, rx, ry);
    level++;
  }
  return d;
}

// The cell with Hilbert index d, built up from the lowest level.
static Cell hilbert_cell(int d, int order) {
  const int n = 1 << order;
  int x = 0;
  int y = 0;
  int t = d;
  for (int s = 1; s < n; s *= 2) {
    const int rx = 1 & (t / 2);
    const int ry = 1 & (t ^ rx);
    rotate_quadrant(s, &x, &y, rx, ry);
    x += s * rx;
    y += s * ry;
    t /= 4;
  }
  return (Cell){x, y};
}

static Cell cell_at(int d, int order, bool hilbert) { return hilbert ? hilbert_cell(d, order) : z_cell(d, order); }

// The cells as x, y pairs for a path.
static double *positions(const Cells *cells) {
  double *out = AV_NEW(double, 2 * cells->len);
  for (int k = 0; k < cells->len; k++) {
    out[2 * k] = cells->items[k].x;
    out[2 * k + 1] = cells->items[k].y;
  }
  return out;
}

// Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch.
static int draw(AvPlane *plane, int order, bool hilbert) {
  const int n = 1 << order;
  Cells cells = {0};
  int jumps = 0;
  for (int d = 0; d < n * n; d++) {
    const Cell cell = cell_at(d, order, hilbert);
    if (cells.len > 0 && abs(cell.x - av_last(&cells).x) + abs(cell.y - av_last(&cells).y) > 1) {
      jumps++;
    }
    av_push(&cells, cell);
    if (d % 4 == 3 || d == n * n - 1) av_plane_path(plane, "curve", positions(&cells), cells.len, false, "visited");
  }
  return jumps;
}

// Sorted indexes grouped into runs of consecutive numbers.
static Runs ranges(const int *indexes, int count) {
  Runs runs = {0};
  for (int k = 0; k < count; k++) {
    const int d = indexes[k];
    if (runs.len > 0 && av_last(&runs).hi == d - 1) {
      av_last(&runs).hi = d;
    } else {
      av_push(&runs, (Run){d, d});
    }
  }
  return runs;
}

static int by_value(const void *a, const void *b) {
  const int p = *(const int *)a;
  const int q = *(const int *)b;
  return (p > q) - (p < q);
}

// Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges.
static int query(AvPlane *plane, const int *box, int order, bool hilbert, AvTracer *t) {
  const int x1 = box[0], y1 = box[1], x2 = box[2], y2 = box[3];
  av_plane_path(plane, "query",
                ((double[]){x1 - 0.5, y1 - 0.5, x2 + 0.5, y1 - 0.5, x2 + 0.5, y2 + 0.5, x1 - 0.5, y2 + 0.5}), 4, true,
                "frontier");
  AvInts indexes = {0};
  for (int y = y1; y <= y2; y++) {
    for (int x = x1; x <= x2; x++) av_push(&indexes, hilbert ? hilbert_index(x, y, order, NULL) : z_index(x, y, order));
  }
  av_sort(indexes.items, indexes.len, sizeof(int), by_value);
  AvSymbolList *found = av_symbol_list(t, hilbert ? "Hilbert ranges" : "Z ranges");
  const Runs runs = ranges(indexes.items, indexes.len);
  for (int k = 0; k < runs.len; k++) {
    const int lo = runs.items[k].lo;
    const int hi = runs.items[k].hi;
    Cells cells = {0};
    for (int d = lo; d <= hi; d++) av_push(&cells, cell_at(d, order, hilbert));
    double *points = positions(&cells);
    int count = cells.len;
    double stroke[4];
    if (count == 1) {
      const double x = points[0];
      const double y = points[1];
      stroke[0] = x - 0.25;  // a range of one cell is drawn as a short stroke
      stroke[1] = y;
      stroke[2] = x + 0.25;
      stroke[3] = y;
      points = stroke;
      count = 2;
    }
    av_plane_path(plane, av_format("range %d", k + 1), points, count, false, "target");
    av_symbol_list_append(found, hi > lo ? av_format("%d-%d", lo, hi) : av_format("%d", lo));
  }
  return runs.len;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Curve");
  av_legend(t, "frontier", "Query");
  av_legend(t, "target", "Range read");
  const int order = (int)av_get_int(input, "order");
  const int n = 1 << order;
  const int px = (int)av_at_int(av_get(input, "point"), 0);
  const int py = (int)av_at_int(av_get(input, "point"), 1);
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_real(-0.5));
  av_json_put(spec, "x_max", av_real(n - 0.5));
  av_json_put(spec, "y_min", av_real(-0.5));
  av_json_put(spec, "y_max", av_real(n - 0.5));
  av_json_put(spec, "x_label", av_str("x"));
  av_json_put(spec, "y_label", av_str("y"));
  AvPlane *z_plane = av_plane(t, "Z-order", spec);
  AvPlane *h_plane = av_plane(t, "Hilbert", spec);
  av_notef(t, "The grid is %d by %d. The Z-order curve visits the cells in the order of their interleaved bits", n, n);
  const int z_jumps = draw(z_plane, order, false);
  av_set(t, "Z jumps", av_int(z_jumps));
  av_note(t, "The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour");
  const int h_jumps = draw(h_plane, order, true);
  av_set(t, "Hilbert jumps", av_int(h_jumps));
  av_plane_add_labelled(z_plane, px, py, "P", "diamond");
  av_plane_add_labelled(h_plane, px, py, "P", "diamond");
  const char **rows = AV_NEW(const char *, order);
  for (int b = order - 1; b >= 0; b--) rows[order - 1 - b] = av_format("bit %d", b);
  const char *columns[] = {"x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"};
  AvGrid *table = av_table(t, "encoding", rows, order, columns, 6);
  for (int level = 0; level < order; level++) {
    const int b = order - 1 - level;
    const int xb = (px >> b) & 1;
    const int yb = (py >> b) & 1;
    av_grid_set(table, level, X_BIT, xb);
    av_grid_set(table, level, Y_BIT, yb);
    av_grid_set(table, level, Z_DIGIT, 2 * yb + xb);
  }
  const int z = z_index(px, py, order);
  av_set(t, "Z index", av_int(z));
  av_notef(t,
           "P = (%d, %d). Its Z index is its digits read top to bottom, two bits each: %d. The Hilbert digits come "
           "from the same bits after each level's rotation",
           px, py, z);
  const int h = hilbert_index(px, py, order, table);
  av_set(t, "Hilbert index", av_int(h));
  const int *box = av_as_ints(av_get(input, "query"));
  const int z_ranges = query(z_plane, box, order, false, t);
  av_set(t, "Z ranges", av_int(z_ranges));
  const int h_ranges = query(h_plane, box, order, true, t);
  av_set(t, "Hilbert ranges", av_int(h_ranges));
  const char *unit = z_ranges == 1 ? "range" : "ranges";
  av_notef(t,
           "The query covers %d cells. Read from an index sorted along the curve, it takes %d %s on the Z curve and %d "
           "on the Hilbert curve",
           (box[2] - box[0] + 1) * (box[3] - box[1] + 1), z_ranges, unit, h_ranges);
}

ALGOVIZ_TOPIC("geometry/space-filling-curves", run);
