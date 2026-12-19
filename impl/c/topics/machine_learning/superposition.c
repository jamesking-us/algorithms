// Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//
// The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
// Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
// b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
// weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
#include "algoviz/topic.h"

// Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1.
static double **make_examples(AvPrng *prng, int count, int features, double sparsity) {
  double **examples = AV_NEW(double *, count);
  for (int n = 0; n < count; n++) {
    double *x = AV_NEW(double, features);
    for (int i = 0; i < features; i++) {
      const double value = av_prng_next_double(prng);
      const double keep = av_prng_next_double(prng);
      x[i] = keep >= sparsity ? value : 0.0;
    }
    examples[n] = x;
  }
  return examples;
}

// W has one row per hidden dimension and one column per feature; b has one bias per feature.
// W is row-major: w[k * features + i].
typedef struct {
  int features, hidden;
  double *w;
  double *b;
  double *w_velocity;
  double *b_velocity;
  double *h, *z, *delta, *w_slope, *b_slope;  // scratch space
} ToyModel;

static ToyModel new_model(int features, int hidden, AvPrng *prng, double scale) {
  ToyModel model = {features,
                    hidden,
                    AV_NEW(double, hidden * features),
                    AV_NEW(double, features),
                    AV_NEW(double, hidden * features),
                    AV_NEW(double, features),
                    AV_NEW(double, hidden),
                    AV_NEW(double, features),
                    AV_NEW(double, features),
                    AV_NEW(double, hidden * features),
                    AV_NEW(double, features)};
  for (int k = 0; k < hidden; k++) {
    for (int i = 0; i < features; i++) {
      const double draw = av_prng_next_gaussian(prng);
      model.w[k * features + i] = draw * scale;
    }
  }
  return model;
}

// h = W·x: every feature present adds its own direction, scaled by its value.
static void squeeze(const ToyModel *model, const double *x, double *h) {
  for (int k = 0; k < model->hidden; k++) {
    double total = 0.0;
    for (int i = 0; i < model->features; i++) total += model->w[k * model->features + i] * x[i];
    h[k] = total;
  }
}

// Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias.
static void scores(const ToyModel *model, const double *h, double *z) {
  for (int i = 0; i < model->features; i++) {
    double total = model->b[i];
    for (int k = 0; k < model->hidden; k++) total += model->w[k * model->features + i] * h[k];
    z[i] = total;
  }
}

// x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features.
static void rebuild(const ToyModel *model, const double *x, double *y) {
  squeeze(model, x, model->h);
  scores(model, model->h, y);
  for (int i = 0; i < model->features; i++) {
    if (!(y[i] > 0.0)) y[i] = 0.0;
  }
}

// The squared error of the rebuilt features, each weighted by its importance, averaged over examples.
static double loss(const ToyModel *model, double **examples, int count, const double *importance) {
  double total = 0.0;
  double *y = model->z;
  for (int n = 0; n < count; n++) {
    const double *x = examples[n];
    rebuild(model, x, y);
    for (int i = 0; i < model->features; i++) total += importance[i] * (y[i] - x[i]) * (y[i] - x[i]);
  }
  return total / (double)count;
}

// One step of gradient descent with momentum on all the examples.
static void step(ToyModel *model, double **examples, int count, const double *importance, double rate, double momentum) {
  const int features = model->features;
  const int hidden = model->hidden;
  double *w_slope = model->w_slope;
  double *b_slope = model->b_slope;
  for (int k = 0; k < hidden * features; k++) w_slope[k] = 0.0;
  for (int i = 0; i < features; i++) b_slope[i] = 0.0;
  for (int n = 0; n < count; n++) {
    const double *x = examples[n];
    double *h = model->h;
    double *z = model->z;
    double *delta = model->delta;
    squeeze(model, x, h);
    scores(model, h, z);
    // The slope of the loss at each output; a ReLU that is switched off passes nothing back.
    for (int i = 0; i < features; i++) delta[i] = z[i] > 0.0 ? 2.0 * importance[i] * (z[i] - x[i]) : 0.0;
    for (int i = 0; i < features; i++) b_slope[i] += delta[i];
    for (int k = 0; k < hidden; k++) {
      double back = 0.0;  // the error as seen from hidden dimension k
      for (int i = 0; i < features; i++) back += model->w[k * features + i] * delta[i];
      for (int i = 0; i < features; i++) {
        // W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
        w_slope[k * features + i] += h[k] * delta[i] + back * x[i];
      }
    }
  }
  const double total = (double)count;
  for (int k = 0; k < hidden; k++) {
    for (int i = 0; i < features; i++) {
      const int at = k * features + i;
      model->w_velocity[at] = momentum * model->w_velocity[at] - rate * w_slope[at] / total;
      model->w[at] += model->w_velocity[at];
    }
  }
  for (int i = 0; i < features; i++) {
    model->b_velocity[i] = momentum * model->b_velocity[i] - rate * b_slope[i] / total;
    model->b[i] += model->b_velocity[i];
  }
}

// (WᵀW)[i][j]: how strongly feature j shows up in the output for feature i.
static double overlap(const ToyModel *model, int i, int j) {
  double total = 0.0;
  for (int k = 0; k < model->hidden; k++) total += model->w[k * model->features + i] * model->w[k * model->features + j];
  return total;
}

// Each feature's direction as a point with a line from the origin.
static void draw(const ToyModel *model, const char *const *names, AvPlane *plane, const int *points) {
  for (int i = 0; i < model->features; i++) {
    const double x = model->w[i];
    const double y = model->w[model->features + i];
    av_plane_move(plane, points[i], x, y);
    av_plane_path(plane, names[i], ((double[]){0.0, 0.0, x, y}), 2, false, NULL);
  }
}

// Features whose direction is at least half a unit long: the model rebuilds these.
static int count_kept(const ToyModel *model) {
  int kept = 0;
  for (int i = 0; i < model->features; i++) {
    if (overlap(model, i, i) >= 0.25) kept++;
  }
  return kept;
}

// x rounded to two decimals, so that the table shows short numbers.
static double two_decimals(double x) {
  const double scaled = x * 100.0;
  const long long whole = scaled >= 0.0 ? (long long)(scaled + 0.5) : -(long long)(-scaled + 0.5);
  return (double)whole / 100.0;
}

// W transpose W, and the biases in a last column.
static void show_overlap(const ToyModel *model, AvGrid *table) {
  const int features = model->features;
  for (int i = 0; i < features; i++) {
    for (int j = 0; j < features; j++) av_grid_set_real(table, i, j, two_decimals(overlap(model, i, j)));
    av_grid_set_real(table, i, features, two_decimals(model->b[i]));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const int features = av_len(av_get(input, "names"));
  const char **names = av_as_strs(av_get(input, "names"));
  const double *importance = av_as_reals(av_get(input, "importance"));
  const double sparsity = av_get_real(input, "sparsity");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int count = (int)av_get_int(input, "examples");
  double **examples = make_examples(&prng, count, features, sparsity);
  ToyModel model = new_model(features, 2, &prng, av_get_real(input, "start"));

  AvPlane *plane = av_plane(t, "directions", av_get(input, "plane"));
  int *points = AV_NEW(int, features);
  for (int i = 0; i < features; i++) {
    const double x = model.w[i];
    const double y = model.w[features + i];
    const int point = av_plane_add_labelled(plane, x, y, names[i], "dot");
    av_plane_group(plane, point, i);
    av_plane_path(plane, names[i], ((double[]){0.0, 0.0, x, y}), 2, false, NULL);
    points[i] = point;
  }
  AvPlot *chart = av_plot(t, "loss", ((const char *[]){"loss"}), 1, "epoch", "weighted squared error");
  av_set(t, "sparsity", av_real(sparsity));
  av_set(t, "epoch", av_int(0));
  av_plot_add(chart, "loss", 0, loss(&model, examples, count, importance));

  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  const double rate = av_get_real(input, "rate");
  const double momentum = av_get_real(input, "momentum");
  for (int epoch = 1; epoch <= epochs; epoch++) {
    step(&model, examples, count, importance, rate, momentum);
    if (epoch % every == 0 || epoch == epochs) {
      av_set(t, "epoch", av_int(epoch));
      draw(&model, names, plane, points);
      av_plot_add(chart, "loss", epoch, loss(&model, examples, count, importance));
    }
  }

  // W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
  const char **columns = AV_NEW(const char *, features + 1);
  for (int i = 0; i < features; i++) columns[i] = names[i];
  columns[features] = "bias";
  AvGrid *table = av_table(t, "overlap", names, features, columns, features + 1);
  show_overlap(&model, table);
  const int kept = count_kept(&model);
  av_set(t, "features kept", av_int(kept));
  if (kept > 2) {
    av_notef(t, "%d features share 2 dimensions: they cannot all be at right angles, so some of them overlap", kept);
  } else {
    av_notef(t, "%d of %d features keep a direction; the others are left with almost none", kept, features);
  }
}

ALGOVIZ_TOPIC("machine-learning/superposition", run);
