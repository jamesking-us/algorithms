// Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//
// Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
// Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
// beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
// the segment crosses one of the lines it is beyond, and look at the codes again.
#include <stdbool.h>

#include "algoviz/topic.h"

enum { TOP = 8, BOTTOM = 4, RIGHT = 2, LEFT = 1 };
static const int BITS[4] = {TOP, BOTTOM, RIGHT, LEFT};
static const char *const EDGES[4] = {"top", "bottom", "right", "left"};

typedef struct {
  double x_min, y_min, x_max, y_max;
} Window;

// Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it.
static int outcode(const Window *w, double x, double y) {
  int code = 0;
  if (y > w->y_max) {
    code |= TOP;
  } else if (y < w->y_min) {
    code |= BOTTOM;
  }
  if (x > w->x_max) {
    code |= RIGHT;
  } else if (x < w->x_min) {
    code |= LEFT;
  }
  return code;
}

// Write an outcode into its row of the table, one bit per column.
static void show_code(AvGrid *codes, int row, int code) {
  for (int c = 0; c < 4; c++) {
    av_grid_set(codes, row, c, (code & BITS[c]) != 0 ? 1 : 0);
  }
}

// Clip segment k, between points p and q. Puts the part inside the window in kept and returns true, or
// returns false if there is none.
static bool clip(AvPlane *plane, AvGrid *codes, AvTracer *t, const Window *w, int p, int q, int k, double kept[4]) {
  const char *segment = av_format("segment %d", k);
  double x0 = av_plane_x(plane, p);
  double y0 = av_plane_y(plane, p);
  double x1 = av_plane_x(plane, q);
  double y1 = av_plane_y(plane, q);
  const double start_x0 = x0;
  const double start_y0 = y0;
  const double start_x1 = x1;
  const double start_y1 = y1;
  int code0 = outcode(w, x0, y0);
  show_code(codes, 0, code0);
  int code1 = outcode(w, x1, y1);
  show_code(codes, 1, code1);
  while (true) {
    if ((code0 | code1) == 0) {
      av_note(t, "Both outcodes are 0000: the whole segment is inside. Keep it.");
      av_plane_path(plane, segment, ((double[]){x0, y0, x1, y1}), 2, false, "done");
      av_plane_mark_all(plane, ((int[]){p, q}), 2, "done");
      kept[0] = x0;
      kept[1] = y0;
      kept[2] = x1;
      kept[3] = y1;
      return true;
    }
    if ((code0 & code1) != 0) {
      av_note(t, "The outcodes share a bit: both ends are beyond the same line. Nothing is inside.");
      av_plane_path(plane, segment, ((double[]){x0, y0, x1, y1}), 2, false, "rejected");
      av_plane_mark_all(plane, ((int[]){p, q}), 2, "rejected");
      return false;
    }
    // At least one end is outside, and the segment may still cross the window: move that end
    // to where the segment crosses the first line its code says it is beyond.
    const int row = code0 != 0 ? 0 : 1;
    const int code = code0 != 0 ? code0 : code1;
    int column;
    double x;
    double y;
    double line[4];
    if (code & TOP) {
      column = 0;
      x = x0 + (x1 - x0) * (w->y_max - y0) / (y1 - y0);
      y = w->y_max;
      line[0] = av_plane_x_min(plane);
      line[1] = w->y_max;
      line[2] = av_plane_x_max(plane);
      line[3] = w->y_max;
    } else if (code & BOTTOM) {
      column = 1;
      x = x0 + (x1 - x0) * (w->y_min - y0) / (y1 - y0);
      y = w->y_min;
      line[0] = av_plane_x_min(plane);
      line[1] = w->y_min;
      line[2] = av_plane_x_max(plane);
      line[3] = w->y_min;
    } else if (code & RIGHT) {
      column = 2;
      x = w->x_max;
      y = y0 + (y1 - y0) * (w->x_max - x0) / (x1 - x0);
      line[0] = w->x_max;
      line[1] = av_plane_y_min(plane);
      line[2] = w->x_max;
      line[3] = av_plane_y_max(plane);
    } else {
      column = 3;
      x = w->x_min;
      y = y0 + (y1 - y0) * (w->x_min - x0) / (x1 - x0);
      line[0] = w->x_min;
      line[1] = av_plane_y_min(plane);
      line[2] = w->x_min;
      line[3] = av_plane_y_max(plane);
    }
    av_set(t, "clip against", av_str(EDGES[column]));
    av_grid_mark(codes, row, column, "pivot");
    av_plane_path(plane, "clip line", line, 2, false, "pivot");
    // Everything from the original end to the crossing is outside: grey it out, then move the end.
    if (row == 0) {
      av_plane_path(plane, av_format("piece cut off at P%d", k), ((double[]){start_x0, start_y0, x, y}), 2, false,
                    "rejected");
      av_plane_move(plane, p, x, y);
      x0 = x;
      y0 = y;
      code0 = outcode(w, x0, y0);
    } else {
      av_plane_path(plane, av_format("piece cut off at Q%d", k), ((double[]){start_x1, start_y1, x, y}), 2, false,
                    "rejected");
      av_plane_move(plane, q, x, y);
      x1 = x;
      y1 = y;
      code1 = outcode(w, x1, y1);
    }
    av_plane_path(plane, segment, ((double[]){x0, y0, x1, y1}), 2, false, "active");
    av_plane_path(plane, "clip line", NULL, 0, false, NULL);
    av_grid_mark(codes, row, column, "idle");
    show_code(codes, row, row == 0 ? code0 : code1);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Window");
  av_legend(t, "pivot", "Clip line");
  av_legend(t, "active", "Being clipped");
  av_legend(t, "done", "Kept");
  av_legend(t, "rejected", "Cut off");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *bounds = av_get(input, "window");
  const Window w = {av_at_real(bounds, 0), av_at_real(bounds, 1), av_at_real(bounds, 2), av_at_real(bounds, 3)};
  av_plane_path(plane, "window", ((double[]){w.x_min, w.y_min, w.x_max, w.y_min, w.x_max, w.y_max, w.x_min, w.y_max}),
                4, true, "target");
  AvGrid *codes = av_table(t, "outcodes", ((const char *[]){"P", "Q"}), 2, EDGES, 4);
  int k = 0;
  const AvJson *segments = av_get(input, "segments");
  for (int s = 0; s < av_len(segments); s++) {
    const AvJson *segment = av_at(segments, s);
    k++;
    const int p = av_plane_add_labelled(plane, av_at_real(segment, 0), av_at_real(segment, 1), av_format("P%d", k), "dot");
    const int q = av_plane_add_labelled(plane, av_at_real(segment, 2), av_at_real(segment, 3), av_format("Q%d", k), "dot");
    av_plane_path(plane, av_format("segment %d", k),
                  ((double[]){av_plane_x(plane, p), av_plane_y(plane, p), av_plane_x(plane, q), av_plane_y(plane, q)}), 2,
                  false, "active");
    double kept[4];
    clip(plane, codes, t, &w, p, q, k, kept);
  }
}

ALGOVIZ_TOPIC("geometry/cohen-sutherland-clipping", run);
