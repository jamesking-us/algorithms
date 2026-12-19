// Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//
// Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
// part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
// line a new vertex is made at the crossing. The output of one pass is the input of the next.
#include "algoviz/topic.h"

static const double FAR = 100.0;  // how far to extend a window edge each way, to draw the whole line it lies on

// Positive when p is left of the directed line a -> b, negative when right, zero when on it.
static double cross(double ax, double ay, double bx, double by, double px, double py) {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

// The polygon's vertices by name, for the variables panel.
static const char *names(const AvStrs *labels, const AvInts *polygon) {
  if (polygon->len == 0) return "(empty)";
  const char *text = "";
  for (int k = 0; k < polygon->len; k++) {
    text = av_format("%s%s%s", text, k == 0 ? "" : " ", labels->items[polygon->items[k]]);
  }
  return text;
}

// Where the polygon's vertices are: x0, y0, x1, y1, ...
static double *positions(const AvPlane *plane, const AvInts *polygon) {
  double *out = AV_NEW(double, 2 * polygon->len + 1);
  for (int k = 0; k < polygon->len; k++) {
    out[2 * k] = av_plane_x(plane, polygon->items[k]);
    out[2 * k + 1] = av_plane_y(plane, polygon->items[k]);
  }
  return out;
}

// Add point p to the end of this pass's output, and to the line drawn through it.
static void keep(AvPlane *plane, AvTracer *t, const AvStrs *labels, AvInts *output, int p) {
  av_push(output, p);
  if (output->len == 1) {
    av_plane_path(plane, "output", ((double[]){av_plane_x(plane, p), av_plane_y(plane, p)}), 1, false, "tree");
  } else {
    av_plane_extend(plane, "output", av_plane_x(plane, p), av_plane_y(plane, p));
  }
  av_set(t, "output", av_str(names(labels, output)));
}

// Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.
// `labels` names every point so far; the first `corners` are the polygon's own corners and the
// rest are crossings, numbered from 1.
static AvInts clip_pass(AvPlane *plane, AvTracer *t, AvStrs *labels, int corners, const AvInts *polygon, double ax,
                        double ay, double bx, double by) {
  AvInts output = {0};
  int s = av_last(polygon);
  for (int k = 0; k < polygon->len; k++) {
    const int e = polygon->items[k];
    av_plane_pair(plane, s, e);
    const double s_side = cross(ax, ay, bx, by, av_plane_x(plane, s), av_plane_y(plane, s));
    const double e_side = cross(ax, ay, bx, by, av_plane_x(plane, e), av_plane_y(plane, e));
    if ((s_side >= 0) != (e_side >= 0)) {
      // The edge s -> e crosses the line: make a vertex where it does.
      const double x = av_plane_x(plane, s) + (av_plane_x(plane, e) - av_plane_x(plane, s)) * s_side / (s_side - e_side);
      const double y = av_plane_y(plane, s) + (av_plane_y(plane, e) - av_plane_y(plane, s)) * s_side / (s_side - e_side);
      const char *label = av_format("%d", labels->len - corners + 1);
      av_push(labels, label);
      const int crossing = av_plane_add_labelled(plane, x, y, label, "diamond");
      keep(plane, t, labels, &output, crossing);
    }
    if (e_side >= 0) {  // e is inside, or on the line: keep it
      av_plane_mark(plane, e, "done");
      keep(plane, t, labels, &output, e);
    } else {
      av_plane_mark(plane, e, "rejected");
    }
    s = e;
  }
  return output;
}

// Clip the polygon against each edge of the convex window (n corners, x0, y0, ..., counter-clockwise).
// Returns what is left.
static AvInts sutherland_hodgman(AvPlane *plane, AvTracer *t, AvStrs *labels, AvInts polygon, const double *window,
                                 int n) {
  const int corners = labels->len;
  const AvInts none = {0};
  for (int i = 0; i < n; i++) {
    const double ax = window[2 * i];
    const double ay = window[2 * i + 1];
    const double bx = window[2 * ((i + 1) % n)];
    const double by = window[2 * ((i + 1) % n) + 1];
    const double far_a[2] = {ax - FAR * (bx - ax), ay - FAR * (by - ay)};
    const double far_b[2] = {bx + FAR * (bx - ax), by + FAR * (by - ay)};
    av_plane_path(plane, "clip line", ((double[]){far_a[0], far_a[1], far_b[0], far_b[1]}), 2, false, "pivot");
    av_set(t, "input", av_str(names(labels, &polygon)));
    av_set(t, "output", av_str(names(labels, &none)));
    polygon = clip_pass(plane, t, labels, corners, &polygon, ax, ay, bx, by);
    av_plane_path(plane, "output", NULL, 0, false, NULL);
    if (polygon.len == 0) {
      av_plane_path(plane, "polygon", NULL, 0, false, NULL);
      av_note(t, "Nothing is left: the polygon and the window do not overlap.");
      break;
    }
    av_plane_path(plane, "polygon", positions(plane, &polygon), polygon.len, true, "active");
  }
  av_plane_path(plane, "clip line", NULL, 0, false, NULL);
  if (polygon.len > 0) {
    av_plane_path(plane, "polygon", positions(plane, &polygon), polygon.len, true, "done");
  }
  return polygon;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Window");
  av_legend(t, "pivot", "Clip line");
  av_legend(t, "active", "Polygon");
  av_legend(t, "tree", "Output of this pass");
  av_legend(t, "done", "Inside");
  av_legend(t, "rejected", "Outside");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *corners = av_get(input, "window");
  const int n = av_len(corners);
  double *window = AV_NEW(double, 2 * n + 1);
  for (int i = 0; i < n; i++) {
    window[2 * i] = av_at_real(av_at(corners, i), 0);
    window[2 * i + 1] = av_at_real(av_at(corners, i), 1);
  }
  av_plane_path(plane, "window", window, n, true, "target");
  AvStrs labels = {0};
  AvInts polygon = {0};
  const AvJson *list = av_get(input, "polygon");
  for (int k = 0; k < av_len(list); k++) {
    const AvJson *corner = av_at(list, k);
    const char *label = av_format("%c", (char)('A' + labels.len));
    av_push(&labels, label);
    const int added = av_plane_add_labelled(plane, av_at_real(corner, 0), av_at_real(corner, 1), av_last(&labels), "dot");
    av_push(&polygon, added);
  }
  av_plane_path(plane, "polygon", positions(plane, &polygon), polygon.len, true, "active");
  sutherland_hodgman(plane, t, &labels, polygon, window, n);
}

ALGOVIZ_TOPIC("geometry/sutherland-hodgman-clipping", run);
