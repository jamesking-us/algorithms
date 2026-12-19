// Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.
#include "algoviz/topic.h"

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
static const char *const COLOURS[] = {"tree", "active", "done", "pivot"};

// w_x, w_y, b for each class: weights[k * 3 + m].
typedef struct {
  int classes;
  double *w;
} Weights;

// Each class's score w_x·x + w_y·y + b at a position.
static double *scores(const Weights *weights, double x, double y) {
  double *z = AV_NEW(double, weights->classes);
  for (int k = 0; k < weights->classes; k++) {
    const double *w = &weights->w[k * 3];
    z[k] = w[0] * x + w[1] * y + w[2];
  }
  return z;
}

static double largest(const double *z, int n) {
  double top = z[0];
  for (int k = 1; k < n; k++) {
    if (z[k] > top) top = z[k];
  }
  return top;
}

// The softmax of the scores, shifted by the largest score so that no exponential overflows.
static double *probabilities(const Weights *weights, double x, double y) {
  const int n = weights->classes;
  const double *z = scores(weights, x, y);
  const double top = largest(z, n);
  double *p = AV_NEW(double, n);
  for (int k = 0; k < n; k++) p[k] = av_exp(z[k] - top);
  double total = 0.0;
  for (int k = 0; k < n; k++) total += p[k];
  for (int k = 0; k < n; k++) p[k] /= total;
  return p;
}

// The average of -log(probability given to the right class).
static double cross_entropy(const Weights *weights, const double *xs, const double *ys, const int *labels, int count) {
  double total = 0.0;
  for (int i = 0; i < count; i++) {
    const double *z = scores(weights, xs[i], ys[i]);
    const double top = largest(z, weights->classes);
    double spread = 0.0;
    for (int k = 0; k < weights->classes; k++) spread += av_exp(z[k] - top);
    // -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
    total += top + av_log(spread) - z[labels[i]];
  }
  return total / (double)count;
}

// The class with the highest score; the earliest of several equal.
static int predict(const Weights *weights, double x, double y) {
  const double *z = scores(weights, x, y);
  int best = 0;
  for (int k = 1; k < weights->classes; k++) {
    if (z[k] > z[best]) best = k;
  }
  return best;
}

// The part of a convex polygon (x0, y0, x1, y1, ...) where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
static AvReals clip(const AvReals *polygon, double a, double b, double c) {
  AvReals kept = {0};
  const int size = polygon->len / 2;
  for (int k = 0; k < size; k++) {
    const double px = polygon->items[2 * k];
    const double py = polygon->items[2 * k + 1];
    const double qx = polygon->items[2 * ((k + 1) % size)];
    const double qy = polygon->items[2 * ((k + 1) % size) + 1];
    const double p_side = a * px + b * py + c;
    const double q_side = a * qx + b * qy + c;
    if (p_side >= 0.0) {
      av_push(&kept, px);
      av_push(&kept, py);
    }
    if ((p_side >= 0.0) != (q_side >= 0.0)) {
      const double share = p_side / (p_side - q_side);
      av_push(&kept, px + share * (qx - px));
      av_push(&kept, py + share * (qy - py));
    }
  }
  return kept;
}

// Where class k scores at least as high as every other class: the plane cut by one line per rival.
static AvReals region(const AvPlane *plane, const Weights *weights, int k) {
  AvReals polygon = {0};
  const double corners[8] = {av_plane_x_min(plane), av_plane_y_min(plane), av_plane_x_max(plane),
                             av_plane_y_min(plane), av_plane_x_max(plane), av_plane_y_max(plane),
                             av_plane_x_min(plane), av_plane_y_max(plane)};
  for (int m = 0; m < 8; m++) av_push(&polygon, corners[m]);
  const double *w = weights->w;
  for (int j = 0; j < weights->classes; j++) {
    if (j != k && polygon.len > 0) {
      polygon = clip(&polygon, w[k * 3] - w[j * 3], w[k * 3 + 1] - w[j * 3 + 1], w[k * 3 + 2] - w[j * 3 + 2]);
    }
  }
  return polygon.len / 2 >= 3 ? polygon : (AvReals){0};
}

// Start with every score zero and take one step downhill per epoch. Return the weights, one row per class.
static Weights softmax_regression(AvPlane *plane, AvGrid *table, AvPlot *chart, AvTracer *t, const double *xs,
                                  const double *ys, const int *labels, int count, int classes, double rate, int epochs,
                                  int every) {
  const double n = (double)count;
  Weights weights = {classes, AV_NEW(double, classes * 3)};
  for (int epoch = 1; epoch <= epochs; epoch++) {
    av_plot_add(chart, "loss", epoch - 1, cross_entropy(&weights, xs, ys, labels, count));
    // The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
    double *slopes = AV_NEW(double, classes * 3);
    for (int i = 0; i < count; i++) {
      const double *p = probabilities(&weights, xs[i], ys[i]);
      for (int k = 0; k < classes; k++) {
        const double error = p[k] - (labels[i] == k ? 1.0 : 0.0);
        slopes[k * 3] += error * xs[i];
        slopes[k * 3 + 1] += error * ys[i];
        slopes[k * 3 + 2] += error;
      }
    }
    for (int k = 0; k < classes; k++) {
      for (int m = 0; m < 3; m++) weights.w[k * 3 + m] -= rate * slopes[k * 3 + m] / n;
    }

    if (epoch % every == 0 || epoch == epochs) {
      av_set(t, "epoch", av_int(epoch));
      for (int k = 0; k < classes; k++) {
        for (int m = 0; m < 3; m++) av_grid_set_real(table, k, m, weights.w[k * 3 + m]);
        const AvReals polygon = region(plane, &weights, k);
        av_plane_path(plane, av_format("class %d", k + 1), polygon.items, polygon.len / 2, true, COLOURS[k]);
      }
      int wrong = 0;
      for (int i = 0; i < count; i++) {
        if (predict(&weights, xs[i], ys[i]) != labels[i]) wrong++;
      }
      av_set(t, "mistakes", av_int(wrong));
    }
  }
  av_plot_add(chart, "loss", epochs, cross_entropy(&weights, xs, ys, labels, count));
  return weights;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  int classes = 0;
  for (int i = 0; i < count; i++) {
    const int label = (int)av_at_int(av_at(items, i), 2) + 1;
    if (classes < label) classes = label;
  }
  for (int k = 0; k < classes; k++) av_legend(t, COLOURS[k], av_format("Class %d", k + 1));
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  int *labels = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    const AvJson *item = av_at(items, i);
    const int label = (int)av_at_int(item, 2);
    const int point = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    av_plane_group(plane, point, label);
    xs[i] = av_at_real(item, 0);
    ys[i] = av_at_real(item, 1);
    labels[i] = label;
  }
  const char **names = AV_NEW(const char *, classes + 1);
  for (int k = 0; k < classes; k++) names[k] = av_format("class %d", k + 1);
  static const char *const columns[] = {"w_x", "w_y", "b"};
  AvGrid *table = av_table(t, "weights", names, classes, columns, 3);
  static const char *const series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "cross-entropy");
  softmax_regression(plane, table, chart, t, xs, ys, labels, count, classes, av_get_real(input, "learning_rate"),
                     (int)av_get_int(input, "epochs"), (int)av_get_int(input, "every"));
}

ALGOVIZ_TOPIC("machine-learning/softmax-regression", run);
