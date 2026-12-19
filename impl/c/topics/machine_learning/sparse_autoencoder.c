// Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//
// The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
// together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
// has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
// minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
// column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
#include "algoviz/topic.h"

static const double RADIUS = 0.6;  // a unit's dot is drawn this far along its direction, inside the ring of feature labels
static const double MATCH = 0.99;  // a unit within about 8 degrees of a feature's direction (cosine 0.99) has found it

typedef struct {
  double x, y;
} Vec;

// Newton's method for the square root: the same steps in every language.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int k = 0; k < 80; k++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// A unit vector for each angle, given in degrees.
static Vec *feature_directions(const AvJson *angles) {
  Vec *directions = AV_NEW(Vec, av_len(angles));
  for (int i = 0; i < av_len(angles); i++) {
    const double turn = av_at_real(angles, i) * AV_PI / 180.0;
    directions[i] = (Vec){av_cos(turn), av_sin(turn)};
  }
  return directions;
}

// Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is their weighted sum.
static Vec *make_activations(AvPrng *prng, int count, const Vec *directions, int nfeatures, double sparsity) {
  Vec *points = AV_NEW(Vec, count);
  for (int n = 0; n < count; n++) {
    double x = 0.0;
    double y = 0.0;
    for (int i = 0; i < nfeatures; i++) {
      const double value = av_prng_next_double(prng);
      const double keep = av_prng_next_double(prng);
      if (keep >= sparsity) {
        x += value * directions[i].x;
        y += value * directions[i].y;
      }
    }
    points[n] = (Vec){x, y};
  }
  return points;
}

// `units` hidden ReLU units between two numbers in and two numbers out.
typedef struct {
  int units;
  Vec *decoder;  // one direction per unit, kept one unit long
  Vec *encoder;
  double *bias;
  double *code;  // scratch space for one point's code
  Vec *encoder_slope, *decoder_slope;
  double *bias_slope;
} Autoencoder;

static Autoencoder new_autoencoder(int units, AvPrng *prng) {
  Autoencoder model = {units,
                       AV_NEW(Vec, units),
                       AV_NEW(Vec, units),
                       AV_NEW(double, units),
                       AV_NEW(double, units),
                       AV_NEW(Vec, units),
                       AV_NEW(Vec, units),
                       AV_NEW(double, units)};
  for (int j = 0; j < units; j++) {
    const double x = av_prng_next_gaussian(prng);
    const double y = av_prng_next_gaussian(prng);
    const double length = square_root(x * x + y * y);
    if (length > 0.0) {
      model.decoder[j] = (Vec){x / length, y / length};
    } else {
      model.decoder[j] = (Vec){1.0, 0.0};
    }
  }
  // Each unit starts by reading along the direction it writes.
  for (int j = 0; j < units; j++) model.encoder[j] = model.decoder[j];
  return model;
}

// f = ReLU(E·x + b): how strongly each unit fires on this point.
static void encode(const Autoencoder *model, Vec point, double *code) {
  for (int j = 0; j < model->units; j++) {
    const double total = model->bias[j] + model->encoder[j].x * point.x + model->encoder[j].y * point.y;
    code[j] = total > 0.0 ? total : 0.0;
  }
}

// x' = D·f: every firing unit adds its direction, scaled by how strongly it fires.
static Vec decode(const Autoencoder *model, const double *code) {
  double x = 0.0;
  double y = 0.0;
  for (int j = 0; j < model->units; j++) {
    x += code[j] * model->decoder[j].x;
    y += code[j] * model->decoder[j].y;
  }
  return (Vec){x, y};
}

// One step of gradient descent on squared error + penalty · (sum of the code), over all the points.
static void step(Autoencoder *model, const Vec *points, int count, double penalty, double rate) {
  const int units = model->units;
  Vec *encoder_slope = model->encoder_slope;
  Vec *decoder_slope = model->decoder_slope;
  double *bias_slope = model->bias_slope;
  for (int j = 0; j < units; j++) {
    encoder_slope[j] = (Vec){0.0, 0.0};
    decoder_slope[j] = (Vec){0.0, 0.0};
    bias_slope[j] = 0.0;
  }
  double *code = model->code;
  for (int n = 0; n < count; n++) {
    const Vec point = points[n];
    encode(model, point, code);
    const Vec rebuilt = decode(model, code);
    const double error_x = 2.0 * (rebuilt.x - point.x);
    const double error_y = 2.0 * (rebuilt.y - point.y);
    for (int j = 0; j < units; j++) {
      if (code[j] > 0.0) {
        decoder_slope[j].x += error_x * code[j];
        decoder_slope[j].y += error_y * code[j];
        // The penalty pulls every firing unit down by the same amount, however strongly it fires.
        const double back = error_x * model->decoder[j].x + error_y * model->decoder[j].y + penalty;
        encoder_slope[j].x += back * point.x;
        encoder_slope[j].y += back * point.y;
        bias_slope[j] += back;
      }
    }
  }
  const double total = (double)count;
  for (int j = 0; j < units; j++) {
    model->encoder[j].x -= rate * encoder_slope[j].x / total;
    model->encoder[j].y -= rate * encoder_slope[j].y / total;
    model->bias[j] -= rate * bias_slope[j] / total;
    const double x = model->decoder[j].x - rate * decoder_slope[j].x / total;
    const double y = model->decoder[j].y - rate * decoder_slope[j].y / total;
    // Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
    const double length = square_root(x * x + y * y);
    if (length > 0.0) model->decoder[j] = (Vec){x / length, y / length};
  }
}

// What the autoencoder does on the points: how well it rebuilds them and how many units it uses.
typedef struct {
  int *fired;     // the number of points each unit fires on
  double error;   // mean squared distance between a point and its rebuilt copy
  double active;  // mean number of units firing on a point
} Measures;

static Measures measure(const Autoencoder *model, const Vec *points, int count) {
  Measures measures = {AV_NEW(int, model->units), 0.0, 0.0};
  double total = 0.0;
  int firing = 0;
  double *code = model->code;
  for (int n = 0; n < count; n++) {
    const Vec point = points[n];
    encode(model, point, code);
    const Vec rebuilt = decode(model, code);
    total += (rebuilt.x - point.x) * (rebuilt.x - point.x) + (rebuilt.y - point.y) * (rebuilt.y - point.y);
    for (int j = 0; j < model->units; j++) {
      if (code[j] > 0.0) {
        measures.fired[j]++;
        firing++;
      }
    }
  }
  measures.error = total / (double)count;
  measures.active = (double)firing / (double)count;
  return measures;
}

// The cosine of the angle between two unit vectors.
static double cosine(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }

// The feature whose direction is closest to this unit's (the largest cosine; the first one on a tie).
static int nearest_feature(Vec direction, const Vec *features, int nfeatures) {
  int best = 0;
  for (int i = 1; i < nfeatures; i++) {
    if (cosine(direction, features[i]) > cosine(direction, features[best])) best = i;
  }
  return best;
}

// A share as a whole percentage, rounded half away from zero.
static int percent(double share) {
  const double scaled = share * 100.0;
  return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
}

// Most of the movement is early: show every `every` epochs for the first ten times, then a tenth as often.
static bool is_shown(int epoch, int every, int epochs) {
  if (epoch == epochs) return true;
  if (epoch <= 10 * every) return epoch % every == 0;
  return epoch % (10 * every) == 0;
}

// Move each unit's dot to where its direction points now.
static void draw(const Autoencoder *model, AvPlane *plane, const int *dots) {
  for (int j = 0; j < model->units; j++) {
    av_plane_move(plane, dots[j], RADIUS * model->decoder[j].x, RADIUS * model->decoder[j].y);
  }
}

typedef struct {
  int found;  // features some living unit points along
  int dead;   // units that never fire
} Tally;

// Fill the table of units; return how many features were found and how many units never fire.
static Tally report(const Autoencoder *model, const Measures *measures, const Vec *features, int nfeatures,
                    const char *const *names, int count, AvGrid *table, AvPlane *plane, const int *dots) {
  bool *found = AV_NEW(bool, nfeatures);
  Tally tally = {0, 0};
  for (int j = 0; j < model->units; j++) {
    const int row = j;
    const int nearest = nearest_feature(model->decoder[j], features, nfeatures);
    const double closeness = cosine(model->decoder[j], features[nearest]);
    av_grid_set_text(table, row, 0, names[nearest]);
    av_grid_set(table, row, 1, percent(closeness));
    av_grid_set(table, row, 2, percent((double)measures->fired[j] / (double)count));
    if (measures->fired[j] == 0) {
      tally.dead++;
      av_grid_mark(table, row, 2, "target");
      av_plane_mark(plane, dots[j], "target");
    } else if (closeness >= MATCH) {
      found[nearest] = true;
      av_grid_mark(table, row, 0, "done");
      av_plane_mark(plane, dots[j], "done");
    }
  }
  for (int i = 0; i < nfeatures; i++) {
    if (found[i]) tally.found++;
  }
  return tally;
}

static void run(const AvJson *input, AvTracer *t) {
  const char **names = av_as_strs(av_get(input, "names"));
  const int count = av_len(av_get(input, "angles"));
  const Vec *features = feature_directions(av_get(input, "angles"));
  const int units = (int)av_get_int(input, "units");
  const double penalty = av_get_real(input, "penalty");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int npoints = (int)av_get_int(input, "examples");
  const Vec *points = make_activations(&prng, npoints, features, count, av_get_real(input, "sparsity"));
  Autoencoder model = new_autoencoder(units, &prng);
  av_legend(t, "done", "On a feature's direction");
  av_legend(t, "target", "Dead unit");

  AvPlane *plane = av_plane(t, "directions", av_get(input, "plane"));
  for (int i = 0; i < count; i++) {
    av_plane_add_labelled(plane, features[i].x, features[i].y, names[i], "diamond");
    av_plane_path(plane, names[i], ((double[]){0.0, 0.0, features[i].x, features[i].y}), 2, false, NULL);
  }
  int *dots = AV_NEW(int, units);
  const char **unit_names = AV_NEW(const char *, units);
  for (int j = 0; j < units; j++) {
    unit_names[j] = av_format("u%d", j + 1);
    dots[j] = av_plane_add_labelled(plane, RADIUS * model.decoder[j].x, RADIUS * model.decoder[j].y, unit_names[j], "dot");
  }
  AvPlot *error_chart = av_plot(t, "error", ((const char *[]){"error"}), 1, "epoch", "reconstruction error");
  AvPlot *active_chart = av_plot(t, "active", ((const char *[]){"active"}), 1, "epoch", "units firing per point");
  av_set(t, "penalty", av_real(penalty));
  av_set(t, "epoch", av_int(0));
  Measures measures = measure(&model, points, npoints);
  av_plot_add(error_chart, "error", 0, measures.error);
  av_plot_add(active_chart, "active", 0, measures.active);

  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  const double rate = av_get_real(input, "rate");
  for (int epoch = 1; epoch <= epochs; epoch++) {
    step(&model, points, npoints, penalty, rate);
    if (is_shown(epoch, every, epochs)) {
      av_set(t, "epoch", av_int(epoch));
      draw(&model, plane, dots);
      measures = measure(&model, points, npoints);
      av_plot_add(error_chart, "error", epoch, measures.error);
      av_plot_add(active_chart, "active", epoch, measures.active);
    }
  }

  AvGrid *table = av_table(t, "units", unit_names, units, ((const char *[]){"nearest", "cosine %", "fires %"}), 3);
  const Tally tally = report(&model, &measures, features, count, names, npoints, table, plane, dots);
  av_set(t, "features found", av_int(tally.found));
  av_set(t, "dead units", av_int(tally.dead));
  if (tally.dead == units) {
    av_note(t, "Every unit is dead: none fires on any point, so every point is rebuilt as the origin");
  } else if (penalty == 0.0) {
    av_note(t, "With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature");
  } else if (tally.found == count) {
    av_notef(t, "All %d hidden directions are found, each by a unit of its own", tally.found);
  } else if (units < count) {
    av_notef(t, "%d units cannot give %d features a direction each. Features found: %d; the other units sit between features or never fire",
             units, count, tally.found);
  } else {
    av_notef(t, "%d of %d hidden directions are found; %d of %d units are dead", tally.found, count, tally.dead, units);
  }
}

ALGOVIZ_TOPIC("machine-learning/sparse-autoencoder", run);
