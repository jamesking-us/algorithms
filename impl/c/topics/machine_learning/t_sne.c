// t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//
// First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
// space: a bell curve around each point, its width chosen so that every point has about `perplexity`
// effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
// with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
// pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
//
// Matrices are n x n, row-major: m[i * n + j].
#include "algoviz/topic.h"

static double *squared_distances(double **data, int n, int dims) {
  double *result = AV_NEW(double, n * n);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      double total = 0.0;
      for (int d = 0; d < dims; d++) {
        const double diff = data[i][d] - data[j][d];
        total += diff * diff;
      }
      result[i * n + j] = total;
    }
  }
  return result;
}

// p_j|i proportional to exp(-beta * d_ij^2), and the entropy of that distribution in nats.
// Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
// exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell.
static double *conditional_row(const double *distances, int n, int i, double beta, double *entropy) {
  double nearest = -1.0;
  for (int j = 0; j < n; j++) {
    if (j != i && (nearest < 0.0 || distances[j] < nearest)) nearest = distances[j];
  }
  double *row = AV_NEW(double, n);
  double total = 0.0;
  for (int j = 0; j < n; j++) {
    const double value = j == i ? 0.0 : av_exp(-beta * (distances[j] - nearest));
    row[j] = value;
    total += value;
  }
  if (total == 0.0) {
    *entropy = 0.0;  // a point with no neighbours at all
    return row;
  }
  double weighted = 0.0;
  for (int j = 0; j < n; j++) {
    row[j] = row[j] / total;
    weighted += (distances[j] - nearest) * row[j];
  }
  *entropy = av_log(total) + beta * weighted;
  return row;
}

// Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity.
static double *calibrate(const double *distances, int n, int i, double perplexity) {
  const double target = av_log(perplexity);  // perplexity 2^H in bits is e^H in nats
  double beta = 1.0;
  double low = 0.0;
  double high = -1.0;  // no upper bound found yet
  double entropy = 0.0;
  double *row = conditional_row(distances, n, i, beta, &entropy);
  for (int attempt = 0; attempt < 50; attempt++) {
    if (entropy - target < 1e-5 && target - entropy < 1e-5) break;
    if (entropy > target) {
      low = beta;  // too many neighbours: narrow the bell
      beta = high < 0.0 ? beta * 2.0 : (beta + high) / 2.0;
    } else {
      high = beta;  // too few: widen it
      beta = (beta + low) / 2.0;
    }
    row = conditional_row(distances, n, i, beta, &entropy);
  }
  return row;
}

// The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs.
static double *affinities(double **data, int n, int dims, double perplexity, AvGrid *table) {
  const double *distances = squared_distances(data, n, dims);
  double **conditional = AV_NEW(double *, n);
  for (int i = 0; i < n; i++) conditional[i] = calibrate(distances + i * n, n, i, perplexity);
  double *p = AV_NEW(double, n * n);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      p[i * n + j] = (conditional[i][j] + conditional[j][i]) / (2.0 * (double)n);
      av_grid_set_real(table, i, j, p[i * n + j]);
    }
  }
  return p;
}

// The unnormalised 1 / (1 + d^2) for every pair on the plane, into `kernel`; returns their sum.
static double low_affinities(const AvPlane *plane, const int *points, int n, double *kernel) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      kernel[i * n + j] = 0.0;
      if (i != j) {
        const double dx = av_plane_x(plane, points[i]) - av_plane_x(plane, points[j]);
        const double dy = av_plane_y(plane, points[i]) - av_plane_y(plane, points[j]);
        kernel[i * n + j] = 1.0 / (1.0 + dx * dx + dy * dy);
        total += kernel[i * n + j];
      }
    }
  }
  return total;
}

// KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods.
static double divergence(const double *p, int n, const double *kernel, double total) {
  double result = 0.0;
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      if (i != j && p[i * n + j] > 0.0) result += p[i * n + j] * av_log(p[i * n + j] * total / kernel[i * n + j]);
    }
  }
  return result;
}

typedef struct {
  double *kernel;     // n x n
  double *gradients;  // n x 2
  double *velocity;   // n x 2
} Work;

// One step of gradient descent with momentum. Returns the divergence before the step.
static double step(const double *p, AvPlane *plane, const int *points, int n, Work *work, double rate,
                   double momentum, double exaggeration) {
  double *kernel = work->kernel;
  const double total = low_affinities(plane, points, n, kernel);
  const double loss = divergence(p, n, kernel, total);
  for (int i = 0; i < n; i++) {
    double gx = 0.0;
    double gy = 0.0;
    for (int j = 0; j < n; j++) {
      if (i != j) {
        // 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
        const double strength = 4.0 * (exaggeration * p[i * n + j] - kernel[i * n + j] / total) * kernel[i * n + j];
        gx += strength * (av_plane_x(plane, points[i]) - av_plane_x(plane, points[j]));
        gy += strength * (av_plane_y(plane, points[i]) - av_plane_y(plane, points[j]));
      }
    }
    work->gradients[2 * i] = gx;
    work->gradients[2 * i + 1] = gy;
  }
  double *velocity = work->velocity;
  for (int i = 0; i < n; i++) {
    velocity[2 * i] = momentum * velocity[2 * i] - rate * work->gradients[2 * i];
    velocity[2 * i + 1] = momentum * velocity[2 * i + 1] - rate * work->gradients[2 * i + 1];
    av_plane_move(plane, points[i], av_plane_x(plane, points[i]) + velocity[2 * i],
                  av_plane_y(plane, points[i]) + velocity[2 * i + 1]);
  }
  return loss;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *rows = av_get(input, "data");
  const int n = av_len(rows);
  double **data = AV_NEW(double *, n);
  for (int i = 0; i < n; i++) data[i] = av_as_reals(av_at(rows, i));
  const int dims = n > 0 ? av_len(av_at(rows, 0)) : 0;
  const char **names = av_as_strs(av_get(input, "names"));
  AvGrid *table = av_table(t, "affinity", names, av_len(av_get(input, "names")), names, av_len(av_get(input, "names")));
  const double *p = affinities(data, n, dims, av_get_real(input, "perplexity"), table);

  AvPlane *plane = av_plane(t, "layout", av_get(input, "plane"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  int *points = AV_NEW(int, n);
  const AvJson *groups = av_get(input, "groups");
  for (int i = 0; i < n; i++) {
    const double x = av_prng_next_gaussian(&prng) * 0.1;
    const double y = av_prng_next_gaussian(&prng) * 0.1;
    const int point = av_plane_add_labelled(plane, x, y, names[i], "dot");
    av_plane_group(plane, point, (int)av_at_int(groups, i));
    points[i] = point;
  }
  AvPlot *chart = av_plot(t, "divergence", ((const char *[]){"KL divergence"}), 1, "iteration", "KL(P || Q)");

  Work work = {AV_NEW(double, n * n), AV_NEW(double, 2 * n), AV_NEW(double, 2 * n)};
  const int iterations = (int)av_get_int(input, "iterations");
  const int every = (int)av_get_int(input, "every");
  const int early = (int)av_get_int(input, "early");
  const double rate = av_get_real(input, "rate");
  const double momentum = av_get_real(input, "momentum");
  av_set(t, "exaggeration", av_real(av_get_real(input, "exaggeration")));
  av_pause(t);  // the layout is redrawn only every few iterations
  for (int k = 1; k <= iterations; k++) {
    const double exaggeration = k <= early ? av_get_real(input, "exaggeration") : 1.0;
    if (k == early + 1) {
      av_resume(t);
      av_set(t, "exaggeration", av_real(1.0));
      av_note(t, "Early exaggeration ends: the affinities p are no longer multiplied");
      av_pause(t);
    }
    const double loss = step(p, plane, points, n, &work, rate, momentum, exaggeration);
    if (k % every == 0 || k == iterations) {
      av_resume(t);
      av_set(t, "iteration", av_int(k));
      for (int i = 0; i < n; i++) av_plane_move(plane, points[i], av_plane_x(plane, points[i]), av_plane_y(plane, points[i]));
      av_plot_add(chart, "KL divergence", k, loss);
      av_pause(t);
    }
  }
  av_resume(t);
}

ALGOVIZ_TOPIC("machine-learning/t-sne", run);
