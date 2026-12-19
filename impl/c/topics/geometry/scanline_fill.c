// Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//
// An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
// join the active edge list when their row comes and leave it after their top. Sorted by where
// they cross the row, the active edges pair up: the pixels between the first and second are
// inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
// from one row to the next, kept as an exact fraction in integers.
#include <stdbool.h>
#include <stdint.h>

#include "algoviz/topic.h"

static const char LABELS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

// An edge crosses row y at x = num / dy, and num grows by dx from one row to the next.
typedef struct {
  int y_max;
  int num;
  int dy;
  int dx;
} Edge;

// The corners of a polygon: corners[2 * i] and corners[2 * i + 1] are x and y of corner i.
typedef struct {
  const int *corners;
  int n;
} Polygon;

static int corner_x(const Polygon *polygon, int i) { return polygon->corners[2 * i]; }
static int corner_y(const Polygon *polygon, int i) { return polygon->corners[2 * i + 1]; }

// Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A.
static const char *edge_name(int i, int n) { return av_format("%c%c", LABELS[i], LABELS[(i + 1) % n]); }

// The smallest integer at least a / b, for a >= 0 and b > 0.
static int ceil_div(int a, int b) { return (a + b - 1) / b; }

// File every edge that is not horizontal under its lowest row.
static Edge *build_edge_table(AvBuckets *table, const Polygon *polygon, int y_low) {
  const int n = polygon->n;
  Edge *edges = AV_NEW(Edge, n);
  for (int i = 0; i < n; i++) {
    int xa = corner_x(polygon, i);
    int ya = corner_y(polygon, i);
    int xb = corner_x(polygon, (i + 1) % n);
    int yb = corner_y(polygon, (i + 1) % n);
    if (ya > yb) {
      const int x = xa, y = ya;
      xa = xb;
      ya = yb;
      xb = x;
      yb = y;
    }
    edges[i] = (Edge){yb, xa * (yb - ya), yb - ya, xb - xa};
    if (ya != yb) {
      av_buckets_put_label(table, ya - y_low, i, edge_name(i, n));
    }
  }
  return edges;
}

// Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first.
static bool comes_before(const Edge *edges, int a, int b) {
  const Edge *ea = &edges[a];
  const Edge *eb = &edges[b];
  const int64_t xa = (int64_t)ea->num * eb->dy;
  const int64_t xb = (int64_t)eb->num * ea->dy;
  if (xa != xb) return xa < xb;
  const int64_t sa = (int64_t)ea->dx * eb->dy;
  const int64_t sb = (int64_t)eb->dx * ea->dy;
  if (sa != sb) return sa < sb;
  return a < b;
}

// Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
// left or bottom edge. Returns the number of pixels filled.
static int scanline_fill(AvGrid *pixels, AvBuckets *table, AvGrid *active_edges, AvTracer *t, const Polygon *polygon) {
  const int n = polygon->n;
  int y_low = corner_y(polygon, 0);
  int y_high = corner_y(polygon, 0);
  for (int i = 0; i < n; i++) {
    if (corner_y(polygon, i) < y_low) y_low = corner_y(polygon, i);
    if (corner_y(polygon, i) > y_high) y_high = corner_y(polygon, i);
  }
  Edge *edges = build_edge_table(table, polygon, y_low);
  int *rows = AV_NEW(int, n);  // each edge's row in the active edges table
  int count = 0;
  for (int i = 0; i < n; i++) {
    rows[i] = edges[i].dy != 0 ? count++ : -1;
  }
  AvInts active = {0};
  int filled = 0;
  for (int y = y_low; y < y_high; y++) {
    av_set(t, "y", av_int(y));
    // Edges whose lowest row this is join the active list.
    const int bucket = y - y_low;
    while (av_buckets_size(table, bucket) > 0) {
      const int i = av_buckets_peek_key(table, bucket, 0);
      av_buckets_remove(table, bucket, 0);
      av_push(&active, i);
      const int row = rows[i];
      const Edge *e = &edges[i];
      av_grid_set_real(active_edges, row, 0, (double)e->num / e->dy);
      av_grid_set_real(active_edges, row, 1, (double)e->dx / e->dy);
      av_grid_set(active_edges, row, 2, e->y_max);
    }
    // Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
    for (int k = 1; k < active.len; k++) {
      for (int j = k; j > 0 && comes_before(edges, active.items[j], active.items[j - 1]); j--) {
        const int swap = active.items[j];
        active.items[j] = active.items[j - 1];
        active.items[j - 1] = swap;
      }
    }
    const char *order = "";
    for (int k = 0; k < active.len; k++) {
      order = av_format("%s%s%s", order, k == 0 ? "" : " ", edge_name(active.items[k], n));
    }
    av_set(t, "active edges", av_str(order));
    // Fill between the first and second crossing, the third and fourth, and so on.
    const int r = av_grid_rows(pixels) - 1 - y;
    for (int k = 0; k + 1 < active.len; k += 2) {
      const Edge *left = &edges[active.items[k]];
      const Edge *right = &edges[active.items[k + 1]];
      av_grid_mark(active_edges, rows[active.items[k]], 0, "active");
      av_grid_mark(active_edges, rows[active.items[k + 1]], 0, "active");
      for (int x = ceil_div(left->num, left->dy); x < ceil_div(right->num, right->dy); x++) {
        av_grid_mark(pixels, r, x, "done");
        filled++;
      }
      av_grid_mark(active_edges, rows[active.items[k]], 0, "idle");
      av_grid_mark(active_edges, rows[active.items[k + 1]], 0, "idle");
    }
    // Edges whose top is the next row leave; the others step their crossing along.
    AvInts still = {0};
    for (int k = 0; k < active.len; k++) {
      const int i = active.items[k];
      const int row = rows[i];
      Edge *e = &edges[i];
      if (e->y_max == y + 1) {
        av_grid_clear(active_edges, row, 0);
        av_grid_clear(active_edges, row, 1);
        av_grid_clear(active_edges, row, 2);
        av_grid_mark(active_edges, row, 0, "rejected");
      } else {
        e->num += e->dx;
        av_grid_set_real(active_edges, row, 0, (double)e->num / e->dy);
        av_push(&still, i);
      }
    }
    active = still;
  }
  av_set(t, "filled", av_int(filled));
  return filled;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Corner");
  av_legend(t, "done", "Filled");
  av_legend(t, "active", "Span ends");
  av_legend(t, "rejected", "Finished");
  const int width = (int)av_get_int(input, "width");
  const int height = (int)av_get_int(input, "height");
  const AvJson *list = av_get(input, "polygon");
  const int n = av_len(list);
  int *corners = AV_NEW(int, 2 * n + 1);
  for (int i = 0; i < n; i++) {
    corners[2 * i] = (int)av_at_int(av_at(list, i), 0);
    corners[2 * i + 1] = (int)av_at_int(av_at(list, i), 1);
  }
  const Polygon polygon = {corners, n};
  const char **row_labels = AV_NEW(const char *, height + 1);
  const char **col_labels = AV_NEW(const char *, width + 1);
  for (int y = height - 1; y >= 0; y--) row_labels[height - 1 - y] = av_format("%d", y);
  for (int x = 0; x < width; x++) col_labels[x] = av_format("%d", x);
  AvGrid *pixels = av_table(t, "pixels", row_labels, height, col_labels, width);
  for (int i = 0; i < n; i++) {
    av_grid_mark(pixels, height - 1 - corner_y(&polygon, i), corner_x(&polygon, i), "target");
  }
  int y_low = corner_y(&polygon, 0);
  int y_high = corner_y(&polygon, 0);
  for (int i = 0; i < n; i++) {
    if (corner_y(&polygon, i) < y_low) y_low = corner_y(&polygon, i);
    if (corner_y(&polygon, i) > y_high) y_high = corner_y(&polygon, i);
  }
  AvStrs scanlines = {0};
  for (int y = y_low; y < y_high; y++) av_push(&scanlines, av_format("y=%d", y));
  AvBuckets *table = av_labelled_buckets(t, "edge table", y_high - y_low, scanlines.items);
  static const char *const empty[1] = {""};
  AvStrs names = {0};
  for (int i = 0; i < n; i++) {
    if (corner_y(&polygon, i) != corner_y(&polygon, (i + 1) % n)) {
      av_push(&names, edge_name(i, n));
    }
  }
  AvGrid *active_edges = av_table(t, "active edges", names.len > 0 ? names.items : empty, names.len,
                                  ((const char *[]){"x", "dx/dy", "y max"}), 3);
  scanline_fill(pixels, table, active_edges, t, &polygon);
}

ALGOVIZ_TOPIC("geometry/scanline-fill", run);
