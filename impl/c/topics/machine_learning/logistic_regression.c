// Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.
#include <math.h>

#include "algoviz/topic.h"

typedef struct {
  double w1, w2, b;
} Weights;

// The training points: their coordinates and classes.
typedef struct {
  const double *xs;
  const double *ys;
  const int *labels;
  int n;
} Data;

// The average of -log(probability the model gave to the right class).
static double log_loss(const Data *data, double w1, double w2, double b) {
  double total = 0.0;
  for (int i = 0; i < data->n; i++) {
    const double z = w1 * data->xs[i] + w2 * data->ys[i] + b;
    const double margin = data->labels[i] == 1 ? z : -z;
    // -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
    total += av_log(1.0 + av_exp(-margin));
  }
  return total / (double)data->n;
}

// How many points are on the wrong side of the line where the probability is one half.
static int mistakes(const Data *data, double w1, double w2, double b) {
  int wrong = 0;
  for (int i = 0; i < data->n; i++) {
    const int predicted = w1 * data->xs[i] + w2 * data->ys[i] + b > 0.0 ? 1 : 0;
    if (predicted != data->labels[i]) wrong++;
  }
  return wrong;
}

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

// Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b.
static Weights logistic_regression(AvPlane *plane, AvPlot *chart, AvTracer *t, const Data *data, double rate,
                                   int epochs) {
  const double n = (double)data->n;
  double w1 = 0.0;
  double w2 = 0.0;
  double b = 0.0;
  int wrong = mistakes(data, w1, w2, b);
  av_set(t, "mistakes", av_int(wrong));
  av_plot_add(chart, "loss", 0, log_loss(data, w1, w2, b));
  double xy[4];
  for (int epoch = 1; epoch <= epochs; epoch++) {
    // The slope of the loss: each point pulls in proportion to how wrong its probability is.
    double slope1 = 0.0;
    double slope2 = 0.0;
    double slope_b = 0.0;
    for (int i = 0; i < data->n; i++) {
      const double error = av_sigmoid(w1 * data->xs[i] + w2 * data->ys[i] + b) - data->labels[i];
      slope1 += error * data->xs[i];
      slope2 += error * data->ys[i];
      slope_b += error;
    }
    w1 -= rate * slope1 / n;
    w2 -= rate * slope2 / n;
    b -= rate * slope_b / n;
    const int count = boundary(plane, w1, w2, b, xy);
    av_plane_path(plane, "boundary", xy, count, false, NULL);
    const int still_wrong = mistakes(data, w1, w2, b);
    if (still_wrong != wrong) {
      wrong = still_wrong;
      av_set(t, "mistakes", av_int(wrong));
    }
    av_plot_add(chart, "loss", epoch, log_loss(data, w1, w2, b));
  }
  return (Weights){w1, w2, b};
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int n = av_len(items);
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  int *labels = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const AvJson *item = av_at(items, i);
    const int label = (int)av_at_int(item, 2);
    const int point = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    av_plane_group(plane, point, label);
    xs[i] = av_at_real(item, 0);
    ys[i] = av_at_real(item, 1);
    labels[i] = label;
  }
  const char *series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "log loss");
  const Data data = {xs, ys, labels, n};
  logistic_regression(plane, chart, t, &data, av_get_real(input, "learning_rate"), (int)av_get_int(input, "epochs"));
}

ALGOVIZ_TOPIC("machine-learning/logistic-regression", run);
