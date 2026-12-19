// Active learning: let the model choose which points to have labelled, one at a time.
//
// A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
// to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
// least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
// unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
#include "algoviz/topic.h"

typedef struct {
  double *xs, *ys;
  int *labels;
  int size;
} Pool;

// Points scattered around each cluster's centre, each with its cluster's class.
static Pool make_pool(AvPrng *prng, const AvJson *clusters) {
  int total = 0;
  for (int c = 0; c < av_len(clusters); c++) total += (int)av_get_int(av_at(clusters, c), "count");
  Pool pool = {AV_NEW(double, total), AV_NEW(double, total), AV_NEW(int, total), 0};
  for (int c = 0; c < av_len(clusters); c++) {
    const AvJson *cluster = av_at(clusters, c);
    const int count = (int)av_get_int(cluster, "count");
    for (int n = 0; n < count; n++) {
      const double dx = av_prng_next_gaussian(prng);
      const double dy = av_prng_next_gaussian(prng);
      pool.xs[pool.size] = av_get_real(cluster, "x") + av_get_real(cluster, "spread") * dx;
      pool.ys[pool.size] = av_get_real(cluster, "y") + av_get_real(cluster, "spread") * dy;
      pool.labels[pool.size] = (int)av_get_int(cluster, "label");
      pool.size++;
    }
  }
  return pool;
}

// Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the two
// weights keeps them finite when the labelled points can be split perfectly.
static void fit(double w[3], const Pool *pool, const int *chosen, int chosen_count, int steps, double rate,
                double penalty) {
  w[0] = 0.0;
  w[1] = 0.0;
  w[2] = 0.0;
  const double n = (double)chosen_count;
  for (int step = 0; step < steps; step++) {
    double slope[3] = {0.0, 0.0, 0.0};
    for (int c = 0; c < chosen_count; c++) {
      const int i = chosen[c];
      const double error = av_sigmoid(w[0] + w[1] * pool->xs[i] + w[2] * pool->ys[i]) - pool->labels[i];
      slope[0] += error;
      slope[1] += error * pool->xs[i];
      slope[2] += error * pool->ys[i];
    }
    w[0] -= rate * slope[0] / n;
    w[1] -= rate * (slope[1] / n + penalty * w[1]);
    w[2] -= rate * (slope[2] / n + penalty * w[2]);
  }
}

// The percentage of the whole pool the model classifies correctly.
static int accuracy(const double w[3], const Pool *pool) {
  int right = 0;
  for (int k = 0; k < pool->size; k++) {
    if ((w[0] + w[1] * pool->xs[k] + w[2] * pool->ys[k] >= 0.0) == (pool->labels[k] == 1)) right++;
  }
  return 100 * right / pool->size;
}

// Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found. Writes them
// into ends as x0, y0, x1, y1 and returns how many there are.
static int boundary(const double w[3], const AvPlane *plane, double ends[4]) {
  int found = 0;
  if (w[2] != 0.0) {
    const double xs[2] = {av_plane_x_min(plane), av_plane_x_max(plane)};
    for (int e = 0; e < 2; e++) {
      const double x = xs[e];
      const double y = -(w[0] + w[1] * x) / w[2];
      if (av_plane_y_min(plane) <= y && y <= av_plane_y_max(plane) && found < 2) {
        ends[2 * found] = x;
        ends[2 * found + 1] = y;
        found++;
      }
    }
  }
  if (w[1] != 0.0) {
    const double ys[2] = {av_plane_y_min(plane), av_plane_y_max(plane)};
    for (int e = 0; e < 2; e++) {
      const double y = ys[e];
      const double x = -(w[0] + w[2] * y) / w[1];
      if (av_plane_x_min(plane) < x && x < av_plane_x_max(plane) && found < 2) {
        ends[2 * found] = x;
        ends[2 * found + 1] = y;
        found++;
      }
    }
  }
  return found;
}

// The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie).
static int most_uncertain(const double w[3], const Pool *pool, const bool *labelled) {
  int best = -1;
  double best_margin = 0.0;
  for (int k = 0; k < pool->size; k++) {
    if (labelled[k]) continue;
    double margin = w[0] + w[1] * pool->xs[k] + w[2] * pool->ys[k];
    margin = margin >= 0.0 ? margin : -margin;
    if (best < 0 || margin < best_margin) {
      best = k;
      best_margin = margin;
    }
  }
  return best;
}

// An unlabelled point chosen at random.
static int any_unlabelled(AvPrng *prng, const bool *labelled, int size) {
  int *left = AV_NEW(int, size);
  int count = 0;
  for (int k = 0; k < size; k++) {
    if (!labelled[k]) left[count++] = k;
  }
  return left[av_prng_next_int(prng, count)];
}

static int first_of(const int *labels, int size, int label) {
  for (int k = 0; k < size; k++) {
    if (labels[k] == label) return k;
  }
  return size;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Pool pool = make_pool(&prng, av_get(input, "clusters"));
  const int steps = (int)av_get_int(input, "steps");
  const double rate = av_get_real(input, "rate");
  const double penalty = av_get_real(input, "penalty");
  const int queries = (int)av_get_int(input, "queries");
  const int size = pool.size;
  av_legend(t, "done", "Asked by uncertainty sampling");
  av_legend(t, "frontier", "Asked by random sampling");

  AvPlane *plane = av_plane(t, "pool", av_get(input, "plane"));
  for (int k = 0; k < size; k++) av_plane_add(plane, pool.xs[k], pool.ys[k]);
  static const char *const series[] = {"uncertainty", "random"};
  AvPlot *chart = av_plot_with(t, "accuracy on the pool", series, 2, "labels", "accuracy %",
                               ((AvPlotOptions){.y_min = 0, .y_max = 100}));
  int *all = AV_NEW(int, size);
  for (int k = 0; k < size; k++) all[k] = k;
  double everything[3];
  fit(everything, &pool, all, size, steps, rate, penalty);
  const int best = accuracy(everything, &pool);
  av_plot_reference(chart, "every label", best);

  // Both strategies start from the same two labels: the first point of each class.
  const int first[2] = {first_of(pool.labels, size, 0), first_of(pool.labels, size, 1)};
  int *asked[2] = {AV_NEW(int, queries + 2), AV_NEW(int, queries + 2)};
  int asked_count[2] = {2, 2};
  bool *labelled[2] = {AV_NEW(bool, size), AV_NEW(bool, size)};
  for (int f = 0; f < 2; f++) {
    const int k = first[f];
    asked[0][f] = k;
    asked[1][f] = k;
    labelled[0][k] = true;
    labelled[1][k] = true;
    av_plane_group(plane, k, pool.labels[k]);
    av_plane_mark(plane, k, "done");
  }
  int reached[2] = {0, 0};  // how many labels each strategy needed to come within 2 points of the every-label model
  av_note(t,
          "One labelled point of each class to start. Each round both strategies fit a logistic regression and ask "
          "for one more label");
  for (int round = 0; round <= queries; round++) {
    for (int s = 0; s < 2; s++) {
      double w[3];
      fit(w, &pool, asked[s], asked_count[s], steps, rate, penalty);
      double ends[4];
      const int found = boundary(w, plane, ends);
      av_plane_path(plane, av_format("%s boundary", series[s]), ends, found, false, s == 0 ? "path" : "frontier");
      const int score = accuracy(w, &pool);
      const int count = asked_count[s];
      av_plot_add(chart, series[s], count, score);
      if (reached[s] == 0 && score >= best - 2) reached[s] = count;
      if (round == queries) continue;
      const int k = s == 0 ? most_uncertain(w, &pool, labelled[s]) : any_unlabelled(&prng, labelled[s], size);
      labelled[s][k] = true;
      asked[s][asked_count[s]++] = k;
      av_plane_group(plane, k, pool.labels[k]);
      if (s == 0 || !labelled[0][k]) av_plane_mark(plane, k, s == 0 ? "done" : "frontier");
    }
    av_set(t, "labels", av_int(asked_count[0]));
  }

  const char *every = av_format("the model given every label (%d%%)", best);
  if (reached[0] > 0 && reached[1] > 0) {
    av_notef(t, "Within 2 points of %s: uncertainty sampling after %d labels, random sampling after %d", every,
             reached[0], reached[1]);
  } else if (reached[1] > 0) {
    av_notef(t,
             "Random sampling comes within 2 points of %s after %d labels; uncertainty sampling never does. Asking "
             "only near its own boundary, it never learns what it does not know",
             every, reached[1]);
  } else if (reached[0] > 0) {
    av_notef(t, "Uncertainty sampling comes within 2 points of %s after %d labels; random sampling never does", every,
             reached[0]);
  } else {
    av_notef(t, "Neither strategy comes within 2 points of %s in %d labels", every, asked_count[0]);
  }
}

ALGOVIZ_TOPIC("machine-learning/active-learning", run);
