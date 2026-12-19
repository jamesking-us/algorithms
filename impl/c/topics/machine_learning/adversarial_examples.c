// Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//
// A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
// Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
// the same small amount, up or down according to the sign of the slope of the loss with respect to that
// coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
// tried for comparison.
#include "algoviz/topic.h"

typedef struct {
  int count;
  int dim;
  double **points;
  int *labels;
} Data;

// The training points and their classes (0 or 1).
//
// "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at -shift,
// with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1 inside a circle.
static Data make_data(AvPrng *prng, const AvJson *spec, int dim) {
  const int count = (int)av_get_int(spec, "count");
  const bool ring = strcmp(av_get_str(spec, "kind"), "ring") == 0;
  Data data = {count, ring ? 2 : dim, AV_NEW(double *, count), AV_NEW(int, count)};
  for (int k = 0; k < count; k++) {
    if (ring) {
      const double radius = av_get_real(spec, "radius");
      const double first = av_prng_next_double(prng);
      const double second = av_prng_next_double(prng);
      const double x = 2.0 * first - 1.0;
      const double y = 2.0 * second - 1.0;
      data.points[k] = AV_NEW(double, 2);
      data.points[k][0] = x;
      data.points[k][1] = y;
      data.labels[k] = x * x + y * y < radius * radius ? 1 : 0;
    } else {
      const int label = k % 2;
      const double centre = label == 1 ? av_get_real(spec, "shift") : -av_get_real(spec, "shift");
      double *point = AV_NEW(double, dim);
      for (int i = 0; i < dim; i++) {
        const double bump = av_prng_next_gaussian(prng);
        point[i] = centre + av_get_real(spec, "spread") * bump;
      }
      data.points[k] = point;
      data.labels[k] = label;
    }
  }
  return data;
}

// log(sigmoid(x)), arranged so that neither tail overflows.
static double log_sigmoid(double x) {
  if (x >= 0.0) return -av_log(1.0 + av_exp(-x));
  return x - av_log(1.0 + av_exp(x));
}

// What the attack needs from a classifier: a score (above 0 means class 1), the slope of the loss with
// respect to the input, and a way to train it. Either logistic regression, score = w·x + b, or one hidden
// layer of tanh units, score = v·tanh(W·x + c) + b.
typedef struct {
  bool network;
  int dim;
  int units;
  double *weights;  // logistic: one per input
  double *w;        // network: units x dim, row-major
  double *c;
  double *v;
  double bias;
  double *h;  // scratch space for the hidden values
} Model;

static Model new_logistic(int dim) {
  return (Model){false, dim, 0, AV_NEW(double, dim), NULL, NULL, NULL, 0.0, NULL};
}

static Model new_network(int dim, int hidden, AvPrng *prng) {
  Model model = {true,
                 dim,
                 hidden,
                 NULL,
                 AV_NEW(double, hidden * dim),
                 AV_NEW(double, hidden),
                 AV_NEW(double, hidden),
                 0.0,
                 AV_NEW(double, hidden)};
  for (int j = 0; j < hidden; j++) {
    for (int i = 0; i < dim; i++) model.w[j * dim + i] = av_prng_next_gaussian(prng);
  }
  for (int j = 0; j < hidden; j++) {
    const double draw = av_prng_next_gaussian(prng);
    model.v[j] = draw * 0.5;
  }
  return model;
}

static void hidden_of(const Model *model, const double *x, double *values) {
  for (int j = 0; j < model->units; j++) {
    double total = model->c[j];
    for (int i = 0; i < model->dim; i++) total += model->w[j * model->dim + i] * x[i];
    values[j] = av_tanh(total);
  }
}

static double score(const Model *model, const double *x) {
  if (!model->network) {
    double total = model->bias;
    for (int i = 0; i < model->dim; i++) total += model->weights[i] * x[i];
    return total;
  }
  double *h = model->h;
  hidden_of(model, x, h);
  double total = model->bias;
  for (int j = 0; j < model->units; j++) total += model->v[j] * h[j];
  return total;
}

// The slope of the loss with respect to each coordinate of the input.
static double *input_slope(const Model *model, const double *x, int label) {
  double *slope = AV_NEW(double, model->dim);
  if (!model->network) {
    // (p - label)·w
    const double error = av_sigmoid(score(model, x)) - label;
    for (int i = 0; i < model->dim; i++) slope[i] = error * model->weights[i];
    return slope;
  }
  // Backpropagation carried one step further than training needs: down to the input itself.
  double *h = model->h;
  hidden_of(model, x, h);
  double total = model->bias;
  for (int j = 0; j < model->units; j++) total += model->v[j] * h[j];
  const double error = av_sigmoid(total) - label;
  for (int j = 0; j < model->units; j++) {
    const double back = error * model->v[j] * (1.0 - h[j] * h[j]);
    for (int i = 0; i < model->dim; i++) slope[i] += back * model->w[j * model->dim + i];
  }
  return slope;
}

// One step of gradient descent on the mean loss over all the points.
static void step(Model *model, const Data *data, double rate, double *scratch) {
  const double count = (double)data->count;
  const int dim = model->dim;
  if (!model->network) {
    double *slope = scratch;
    for (int i = 0; i < dim; i++) slope[i] = 0.0;
    double bias_slope = 0.0;
    for (int k = 0; k < data->count; k++) {
      const double error = av_sigmoid(score(model, data->points[k])) - data->labels[k];
      for (int i = 0; i < dim; i++) slope[i] += error * data->points[k][i];
      bias_slope += error;
    }
    for (int i = 0; i < dim; i++) model->weights[i] -= rate * slope[i] / count;
    model->bias -= rate * bias_slope / count;
    return;
  }
  const int units = model->units;
  double *w_slope = scratch;
  double *c_slope = scratch + units * dim;
  double *v_slope = c_slope + units;
  for (int k = 0; k < units * dim + 2 * units; k++) scratch[k] = 0.0;
  double bias_slope = 0.0;
  double *h = model->h;
  for (int k = 0; k < data->count; k++) {
    hidden_of(model, data->points[k], h);
    double total = model->bias;
    for (int j = 0; j < units; j++) total += model->v[j] * h[j];
    const double error = av_sigmoid(total) - data->labels[k];
    bias_slope += error;
    for (int j = 0; j < units; j++) {
      v_slope[j] += error * h[j];
      const double back = error * model->v[j] * (1.0 - h[j] * h[j]);
      c_slope[j] += back;
      for (int i = 0; i < dim; i++) w_slope[j * dim + i] += back * data->points[k][i];
    }
  }
  for (int j = 0; j < units; j++) {
    model->v[j] -= rate * v_slope[j] / count;
    model->c[j] -= rate * c_slope[j] / count;
    for (int i = 0; i < dim; i++) model->w[j * dim + i] -= rate * w_slope[j * dim + i] / count;
  }
  model->bias -= rate * bias_slope / count;
}

// The mean of -log(probability given to the true class).
static double mean_loss(const Model *model, const Data *data) {
  double total = 0.0;
  for (int k = 0; k < data->count; k++) {
    const double s = score(model, data->points[k]);
    total -= data->labels[k] == 1 ? log_sigmoid(s) : log_sigmoid(-s);
  }
  return total / (double)data->count;
}

static int predicts(const Model *model, const double *x) { return score(model, x) > 0.0 ? 1 : 0; }

// The probability the model gives to the point's true class, as a whole percentage.
static int true_class_percent(const Model *model, const double *x, int label) {
  const double s = score(model, x);
  return (int)(av_sigmoid(label == 1 ? s : -s) * 100.0 + 0.5);
}

// A correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.
//
// Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1 if the
// model gets every point wrong.
static int pick_point(const Model *model, const Data *data, const char *rule) {
  AvInts ranked = {0};
  for (int k = 0; k < data->count; k++) {
    if (predicts(model, data->points[k]) == data->labels[k]) av_push(&ranked, k);
  }
  for (int a = 1; a < ranked.len; a++) {
    int b = a;
    while (b > 0 && fabs(score(model, data->points[ranked.items[b]])) <
                        fabs(score(model, data->points[ranked.items[b - 1]]))) {
      const int swap = ranked.items[b];
      ranked.items[b] = ranked.items[b - 1];
      ranked.items[b - 1] = swap;
      b--;
    }
  }
  if (ranked.len == 0) return -1;
  if (strcmp(rule, "nearest") == 0) return ranked.items[0];
  if (strcmp(rule, "surest") == 0) return av_last(&ranked);
  return ranked.items[ranked.len / 2];
}

static double sign(double x) { return x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0; }

// The point with every coordinate changed by `size` in its given direction (+1, -1 or 0).
static double *moved(const double *x, const double *directions, int dim, double size) {
  double *there = AV_NEW(double, dim);
  for (int i = 0; i < dim; i++) there[i] = x[i] + size * directions[i];
  return there;
}

// Up or down for each coordinate, by coin flip.
static double *random_signs(AvPrng *prng, int dim) {
  double *signs = AV_NEW(double, dim);
  for (int i = 0; i < dim; i++) signs[i] = av_prng_next_int(prng, 2) == 1 ? 1.0 : -1.0;
  return signs;
}

// Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture.
// The ends go into `ends` as x0, y0, x1, y1; returns how many there are.
static int boundary_line(const Model *model, const AvPlane *plane, double *ends) {
  const double wx = model->weights[0];
  const double wy = model->weights[1];
  double found[8];
  int count = 0;
  if (wy != 0.0) {
    const double xs[2] = {av_plane_x_min(plane), av_plane_x_max(plane)};
    for (int k = 0; k < 2; k++) {
      const double x = xs[k];
      const double y = -(model->bias + wx * x) / wy;
      if (av_plane_y_min(plane) <= y && y <= av_plane_y_max(plane)) {
        found[2 * count] = x;
        found[2 * count + 1] = y;
        count++;
      }
    }
  }
  if (wx != 0.0) {
    const double ys[2] = {av_plane_y_min(plane), av_plane_y_max(plane)};
    for (int k = 0; k < 2; k++) {
      const double y = ys[k];
      const double x = -(model->bias + wy * y) / wx;
      if (av_plane_x_min(plane) < x && x < av_plane_x_max(plane)) {
        found[2 * count] = x;
        found[2 * count + 1] = y;
        count++;
      }
    }
  }
  if (count > 2) count = 2;
  for (int k = 0; k < 2 * count; k++) ends[k] = found[k];
  return count;
}

// A value in hundredths, rounded half away from zero, so that it can be drawn as a bar.
static int hundredths(double x) {
  const double scaled = x * 100.0;
  return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
}

static int *all_hundredths(const double *values, int n) {
  int *bars = AV_NEW(int, n);
  for (int k = 0; k < n; k++) bars[k] = hundredths(values[k]);
  return bars;
}

static void attack_row(AvGrid *table, const char *label, double size, int percent, bool flipped) {
  const int row = av_grid_add_row(table, label);
  av_grid_set_real(table, row, 0, size);
  av_grid_set(table, row, 1, percent);
  av_grid_set_text(table, row, 2, flipped ? "yes" : "no");
  if (flipped) av_grid_mark(table, row, 2, "target");
}

// The classifier's probability of class 1 at a point of the picture.
static double field(void *context, double x, double y) {
  return av_sigmoid(score(context, ((const double[]){x, y})));
}

static void run(const AvJson *input, AvTracer *t) {
  const int dim = (int)av_get_int(input, "dim");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Data data = make_data(&prng, av_get(input, "data"), dim);
  const bool is_network = strcmp(av_get_str(input, "model"), "network") == 0;
  Model model = is_network ? new_network(dim, (int)av_get_int(input, "hidden"), &prng) : new_logistic(dim);
  double *scratch = AV_NEW(double, model.units * dim + 2 * model.units + dim);
  av_legend(t, "target", "Flipped");
  av_legend(t, "pivot", "The point attacked");
  av_legend(t, "done", "Gradient-sign step");
  av_legend(t, "visited", "Random step");

  const bool flat = dim == 2;  // two inputs can be drawn as a picture; more are drawn as bars
  AvPlane *plane = NULL;
  int *dots = AV_NEW(int, data.count);
  if (flat) {
    plane = av_plane(t, "points", av_get(input, "plane"));
    for (int k = 0; k < data.count; k++) {
      dots[k] = av_plane_add_labelled(plane, data.points[k][0], data.points[k][1], NULL,
                                      data.labels[k] == 1 ? "diamond" : "dot");
    }
  }
  AvPlot *chart = av_plot(t, "loss", ((const char *[]){"loss"}), 1, "epoch", "training loss");
  av_plot_add(chart, "loss", 0, mean_loss(&model, &data));
  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  const double rate = av_get_real(input, "rate");
  for (int epoch = 1; epoch <= epochs; epoch++) {
    step(&model, &data, rate, scratch);
    if (epoch % every == 0 || epoch == epochs) av_plot_add(chart, "loss", epoch, mean_loss(&model, &data));
  }
  int right = 0;
  for (int k = 0; k < data.count; k++) {
    if (predicts(&model, data.points[k]) == data.labels[k]) right++;
  }
  av_set(t, "training accuracy %", av_int((int)(right * 100.0 / (double)data.count + 0.5)));
  if (flat) {
    av_plane_field(plane, 33, 33, field, &model, false);
    if (!is_network) {
      double ends[4];
      if (boundary_line(&model, plane, ends) == 2) av_plane_path(plane, "boundary", ends, 2, false, NULL);
    }
  }

  const int target = pick_point(&model, &data, av_get_str(input, "pick"));
  if (target < 0) {
    av_note(t, "The classifier gets every point wrong: there is no correct answer to flip");
    return;
  }
  const double *x = data.points[target];
  const int label = data.labels[target];
  const double *slope = input_slope(&model, x, label);
  double *directions = AV_NEW(double, dim);
  for (int i = 0; i < dim; i++) directions[i] = sign(slope[i]);
  static const char *const no_rows[1] = {NULL};
  AvGrid *table = av_table(t, "attack", no_rows, 0, ((const char *[]){"step size", "true class %", "flipped"}), 3);
  const int before = true_class_percent(&model, x, label);
  av_set(t, "true class % before", av_int(before));
  AvArray *inputs = NULL;
  if (flat) {
    av_plane_mark(plane, dots[target], "pivot");
    av_notef(t, "The point attacked is a class %d point the classifier gives %d%% to; the loss rises fastest along the gradient's signs",
             label, before);
  } else {
    inputs = av_array(t, "input x 100", all_hundredths(x, dim), dim);
    av_notef(t, "A class %d point with %d inputs, given %d%%; each bar is one input, in hundredths", label, dim, before);
  }

  // Try steps of growing size along the signs of the gradient until the answer flips.
  double found = 0.0;
  int found_hundredths = 0;  // the step size as a whole number of hundredths, for the notes
  int mark = -1;
  const AvJson *sizes = av_get(input, "sizes");
  for (int s = 0; s < av_len(sizes); s++) {
    const int step_size = (int)av_at_int(sizes, s);
    const double size = step_size / 100.0;
    const double *there = moved(x, directions, dim, size);
    const bool flipped = predicts(&model, there) != label;
    attack_row(table, "sign step", size, true_class_percent(&model, there, label), flipped);
    if (flat) {
      if (mark < 0) {
        mark = av_plane_add_labelled(plane, there[0], there[1], "moved", label == 1 ? "diamond" : "dot");
      } else {
        av_plane_move(plane, mark, there[0], there[1]);
      }
      av_plane_path(plane, "sign step", ((double[]){x[0], x[1], there[0], there[1]}), 2, false, "done");
    }
    if (flipped) {
      found = size;
      found_hundredths = step_size;
      if (flat) av_plane_mark(plane, mark, "target");
      break;
    }
  }
  if (found_hundredths == 0) {
    av_note(t, "None of these step sizes flips the answer: this point is too far from the boundary for them");
    return;
  }
  av_set(t, "smallest step that flips", av_real(found));

  AvPlot *walk = NULL;
  if (!flat) {
    // Change the inputs one at a time and watch the score: every change pushes it the same way.
    walk = av_plot(t, "score", ((const char *[]){"sign step", "random step"}), 2, "inputs changed",
                   "score (below 0 is class 0)");
    double *current = AV_NEW(double, dim);
    for (int i = 0; i < dim; i++) current[i] = x[i];
    av_plot_add(walk, "sign step", 0, score(&model, current));
    for (int i = 0; i < dim; i++) {
      current[i] = x[i] + found * directions[i];
      av_array_set(inputs, i, hundredths(current[i]));
      av_plot_add(walk, "sign step", i + 1, score(&model, current));
    }
  }

  const int tries = (int)av_get_int(input, "random");
  int flips = 0;
  for (int k = 0; k < tries; k++) {
    const double *signs = random_signs(&prng, dim);
    const double *there = moved(x, signs, dim, found);
    const bool flipped = predicts(&model, there) != label;
    if (flipped) flips++;
    if (flat) {
      const char *name = av_format("random %d", k + 1);
      attack_row(table, name, found, true_class_percent(&model, there, label), flipped);
      av_plane_path(plane, name, ((double[]){x[0], x[1], there[0], there[1]}), 2, false, "visited");
    } else if (k == 0) {
      double *current = AV_NEW(double, dim);
      for (int i = 0; i < dim; i++) current[i] = x[i];
      av_plot_add(walk, "random step", 0, score(&model, current));
      for (int i = 0; i < dim; i++) {
        current[i] = there[i];
        av_plot_add(walk, "random step", i + 1, score(&model, current));
      }
    }
  }
  if (tries > 0) {
    av_set(t, "random steps tried", av_int(tries));
    av_set(t, "random steps that flipped", av_int(flips));
  }
  if (!flat && tries > 0) {
    av_notef(t, "Each input moved by %d hundredths; all %d changes push the score the same way and add up. Of %d random steps of the same size, %d flipped the answer",
             found_hundredths, dim, tries, flips);
  } else if (!flat) {
    av_notef(t, "Each input moved by %d hundredths; all %d changes push the score the same way and add up",
             found_hundredths, dim);
  } else if (tries > 0 && flips == 0) {
    av_notef(t, "None of %d random steps of the same size flips the answer, though with only two coordinates about one in four "
                "would by chance",
             tries);
  } else if (tries > 0) {
    av_notef(t, "%d of %d random steps of the same size leave the answer alone; with only two coordinates, one random choice of "
                "signs in four is the gradient's own",
             tries - flips, tries);
  } else {
    av_notef(t, "A step of %d hundredths per coordinate is enough to carry the point across the boundary",
             found_hundredths);
  }
}

ALGOVIZ_TOPIC("machine-learning/adversarial-examples", run);
