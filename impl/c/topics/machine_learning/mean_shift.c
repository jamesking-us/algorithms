// Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.
#include "algoviz/topic.h"

enum { SIDES = 32 };

// A polygon of SIDES corners standing in for the window's edge, as x0, y0, x1, y1, ...
static const double *circle(double x, double y, double radius) {
  double *corners = AV_NEW(double, 2 * SIDES);
  for (int k = 0; k < SIDES; k++) {
    const double angle = 2.0 * AV_PI * k / SIDES;
    corners[2 * k] = x + radius * av_cos(angle);
    corners[2 * k + 1] = y + radius * av_sin(angle);
  }
  return corners;
}

typedef struct {
  const double *xs;
  const double *ys;
  int n;
  double reach;
} Data;

// The density that a flat window climbs: every point within `reach` adds 1 - (distance / reach)².
static double density(void *context, double x, double y) {
  const Data *data = context;
  double total = 0.0;
  for (int i = 0; i < data->n; i++) {
    const double dx = x - data->xs[i];
    const double dy = y - data->ys[i];
    const double closeness = 1.0 - (dx * dx + dy * dy) / (data->reach * data->reach);
    if (closeness > 0.0) total += closeness;
  }
  return total;
}

// The mean of the points within `reach` of (x, y), and how many there are. Distances are compared squared.
static int window_mean(const double *xs, const double *ys, int n, double reach, double x, double y, double *mean_x,
                       double *mean_y) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  int count = 0;
  for (int i = 0; i < n; i++) {
    const double dx = xs[i] - x;
    const double dy = ys[i] - y;
    if (dx * dx + dy * dy <= reach * reach) {
      sum_x += xs[i];
      sum_y += ys[i];
      count++;
    }
  }
  if (count == 0) {
    *mean_x = x;
    *mean_y = y;
    return 0;
  }
  *mean_x = sum_x / count;
  *mean_y = sum_y / count;
  return count;
}

// Climb from every point in turn. Return the number of the peak each point climbs to.
static int *mean_shift(AvPlane *plane, AvTracer *t, const int *points, int n, double reach, int max_steps) {
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    xs[i] = av_plane_x(plane, points[i]);
    ys[i] = av_plane_y(plane, points[i]);
  }
  AvInts peaks = {0};
  int *assignment = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    av_plane_mark(plane, points[i], "active");
    double x = xs[i];
    double y = ys[i];
    const int climber = av_plane_add_labelled(plane, x, y, NULL, "diamond");
    av_plane_path(plane, "window", circle(x, y, reach), SIDES, true, "active");
    av_plane_path(plane, "climb", ((double[]){x, y}), 1, false, "path");
    for (int step = 1; step <= max_steps; step++) {
      double next_x = 0.0;
      double next_y = 0.0;
      const int count = window_mean(xs, ys, n, reach, x, y, &next_x, &next_y);
      av_set(t, "in window", av_int(count));
      if (next_x == x && next_y == y) break;  // the window is already centred on the mean of what it holds: a peak
      x = next_x;
      y = next_y;
      av_plane_move(plane, climber, x, y);
      av_plane_extend(plane, "climb", x, y);
      av_plane_path(plane, "window", circle(x, y, reach), SIDES, true, "active");
    }

    // Peaks closer together than half a window are the same peak, reached by different routes.
    int found = -1;
    for (int k = 0; k < peaks.len; k++) {
      const double dx = av_plane_x(plane, peaks.items[k]) - x;
      const double dy = av_plane_y(plane, peaks.items[k]) - y;
      if (found < 0 && dx * dx + dy * dy < reach * reach / 4.0) found = k;
    }
    if (found < 0) {
      found = peaks.len;
      av_push(&peaks, climber);
      av_plane_group(plane, climber, found);
      av_set(t, "peaks", av_int(peaks.len));
    } else {
      av_plane_remove(plane, climber);
    }
    av_plane_mark(plane, points[i], "idle");
    av_plane_group(plane, points[i], found);
    assignment[i] = found;
  }
  av_plane_path(plane, "window", NULL, 0, false, NULL);
  av_plane_path(plane, "climb", NULL, 0, false, NULL);
  return assignment;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Window");
  av_legend(t, "path", "Climb");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int n = av_len(items);
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    xs[i] = av_at_real(av_at(items, i), 0);
    ys[i] = av_at_real(av_at(items, i), 1);
  }
  const double reach = av_get_real(input, "bandwidth");
  Data data = {xs, ys, n, reach};
  av_plane_field(plane, 31, 31, density, &data, av_get_bool(input, "relief"));
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) points[i] = av_plane_add(plane, xs[i], ys[i]);
  av_set(t, "bandwidth", av_real(reach));
  mean_shift(plane, t, points, n, reach, (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("machine-learning/mean-shift", run);
