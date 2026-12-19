// Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.
#include <math.h>

#include "algoviz/topic.h"

typedef struct {
  double w1, w2, b;
  bool converged;
} Weights;

// Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise.
static int predict(double w1, double w2, double b, double x, double y) { return w1 * x + w2 * y + b > 0.0 ? 1 : 0; }

// Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane, as x0, y0, x1, y1 in xy.
// Returns how many points: 0 if there is no line.
static int boundary(const AvPlane *plane, double w1, double w2, double b, double xy[4]) {
  if (w1 == 0.0 && w2 == 0.0) return 0;
  if (fabs(w2) >= fabs(w1)) {  // closer to horizontal: one end on the left edge, one on the right
    xy[0] = av_plane_x_min(plane);
    xy[1] = -(w1 * av_plane_x_min(plane) + b) / w2;
    xy[2] = av_plane_x_max(plane);
    xy[3] = -(w1 * av_plane_x_max(plane) + b) / w2;
    return 2;
  }
  xy[0] = -(w2 * av_plane_y_min(plane) + b) / w1;
  xy[1] = av_plane_y_min(plane);
  xy[2] = -(w2 * av_plane_y_max(plane) + b) / w1;
  xy[3] = av_plane_y_max(plane);
  return 2;
}

// Return the weights w1, w2, b and whether an epoch passed without a mistake.
static Weights perceptron(AvPlane *plane, AvPlot *chart, AvTracer *t, const int *points, const int *labels, int count,
                          int max_epochs) {
  double w1 = 0.0;
  double w2 = 0.0;
  double b = 0.0;
  double xy[4];
  for (int epoch = 1; epoch <= max_epochs; epoch++) {
    av_set(t, "epoch", av_int(epoch));
    int mistakes = 0;
    for (int i = 0; i < count; i++) {
      av_plane_probe(plane, points[i]);
      const double x = av_plane_x(plane, points[i]);
      const double y = av_plane_y(plane, points[i]);
      const int error = labels[i] - predict(w1, w2, b, x, y);
      if (error != 0) {
        // The update rule: add the point to the weights if it should be on the
        // positive side, subtract it if it should be on the other.
        mistakes++;
        av_plane_mark(plane, points[i], "active");
        w1 += error * x;
        w2 += error * y;
        b += error;
        const int n = boundary(plane, w1, w2, b, xy);
        av_plane_path(plane, "boundary", xy, n, false, NULL);
        av_plane_mark(plane, points[i], "idle");
      }
    }
    av_plot_add(chart, "mistakes", epoch, mistakes);
    if (mistakes == 0) {
      const int n = boundary(plane, w1, w2, b, xy);
      av_plane_path(plane, "boundary", xy, n, false, "path");
      return (Weights){w1, w2, b, true};
    }
  }
  av_notef(t, "Stopped at the limit of %d epochs: the last one still made mistakes", max_epochs);
  return (Weights){w1, w2, b, false};
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  int *points = AV_NEW(int, count);
  int *labels = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    const AvJson *item = av_at(items, i);
    const int label = (int)av_at_int(item, 2);
    const int point = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    av_plane_group(plane, point, label);
    points[i] = point;
    labels[i] = label;
  }
  const char *series[] = {"mistakes"};
  AvPlot *chart = av_plot(t, "mistakes", series, 1, "epoch", "mistakes");
  perceptron(plane, chart, t, points, labels, count, (int)av_get_int(input, "max_epochs"));
}

ALGOVIZ_TOPIC("machine-learning/perceptron", run);
