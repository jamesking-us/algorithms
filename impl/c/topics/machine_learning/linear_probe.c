// Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//
// The network is small and fixed: its weights are the input. Random points are run through it, the activations
// of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
// predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
// trained on shuffled labels: whatever it scores there, it scores by memorising.
#include "algoviz/topic.h"

enum { READABLE = 90 };  // held-out accuracy, in percent, from which a property counts as read by the probe

// Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases, and the
// output layer is the same sum without the ReLU. Layer k's weights are rows[k] x cols[k], row-major.
typedef struct {
  int depth;
  int *rows;
  int *cols;
  double **weights;
  double **biases;
} Network;

static Network new_network(const AvJson *layers) {
  const int depth = av_len(layers);
  Network network = {depth, AV_NEW(int, depth), AV_NEW(int, depth), AV_NEW(double *, depth), AV_NEW(double *, depth)};
  for (int k = 0; k < depth; k++) {
    const AvJson *layer = av_at(layers, k);
    const AvJson *rows = av_get(layer, "weights");
    network.rows[k] = av_len(rows);
    network.cols[k] = av_len(av_at(rows, 0));
    network.weights[k] = AV_NEW(double, network.rows[k] * network.cols[k]);
    for (int j = 0; j < network.rows[k]; j++) {
      const AvJson *row = av_at(rows, j);
      for (int i = 0; i < av_len(row); i++) network.weights[k][j * network.cols[k] + i] = av_at_real(row, i);
    }
    network.biases[k] = av_as_reals(av_get(layer, "biases"));
  }
  return network;
}

// The values of every layer for one input point: the hidden layers in order, then the output.
static double **activations_of(const Network *network, const double *point) {
  double **result = AV_NEW(double *, network->depth);
  const double *values = point;
  int width = 2;
  const int last = network->depth - 1;
  for (int k = 0; k < network->depth; k++) {
    double *layer = AV_NEW(double, network->rows[k]);
    for (int j = 0; j < network->rows[k]; j++) {
      double total = network->biases[k][j];
      for (int i = 0; i < width; i++) total += network->weights[k][j * network->cols[k] + i] * values[i];
      layer[j] = k == last || total > 0.0 ? total : 0.0;
    }
    result[k] = layer;
    values = layer;
    width = network->rows[k];
  }
  return result;
}

// The property the probe is asked to predict. Each is a fact about the input point alone.
static bool has_property(const char *kind, const double *point) {
  const double x = point[0];
  const double y = point[1];
  if (strcmp(kind, "same sign") == 0) return x * y > 0.0;
  if (strcmp(kind, "right half") == 0) return x > 0.0;
  if (strcmp(kind, "checkerboard") == 0) {
    // Squares half a unit wide, alternately in and out.
    const int column = (int)((x + 1.0) * 2.0);
    const int row = (int)((y + 1.0) * 2.0);
    return (column + row) % 2 == 0;
  }
  return x + y > 0.0;  // "upper right"
}

// log(sigmoid(x)), arranged so that neither tail overflows.
static double log_sigmoid(double x) {
  if (x >= 0.0) return -av_log(1.0 + av_exp(-x));
  return x - av_log(1.0 + av_exp(x));
}

// Logistic regression: a weight for each unit of the layer, and a bias.
typedef struct {
  int width;
  double *weights;
  double bias;
  double *slope;  // scratch space
} Probe;

static Probe new_probe(int width) { return (Probe){width, AV_NEW(double, width), 0.0, AV_NEW(double, width)}; }

static double score(const Probe *probe, const double *activation) {
  double total = probe->bias;
  for (int i = 0; i < probe->width; i++) total += probe->weights[i] * activation[i];
  return total;
}

static bool predicts(const Probe *probe, const double *activation) { return score(probe, activation) > 0.0; }

// The mean of -log(probability given to the true label).
static double probe_loss(const Probe *probe, double **activations, const int *labels, int count) {
  double total = 0.0;
  for (int k = 0; k < count; k++) {
    const double value = score(probe, activations[k]);
    total -= labels[k] == 1 ? log_sigmoid(value) : log_sigmoid(-value);
  }
  return total / (double)count;
}

// One step of gradient descent on the loss over all the training points.
static void probe_step(Probe *probe, double **activations, const int *labels, int count, double rate) {
  double *slope = probe->slope;
  for (int i = 0; i < probe->width; i++) slope[i] = 0.0;
  double bias_slope = 0.0;
  for (int k = 0; k < count; k++) {
    const double error = av_sigmoid(score(probe, activations[k])) - (labels[k] == 1 ? 1.0 : 0.0);
    for (int i = 0; i < probe->width; i++) slope[i] += error * activations[k][i];
    bias_slope += error;
  }
  const double total = (double)count;
  for (int i = 0; i < probe->width; i++) probe->weights[i] -= rate * slope[i] / total;
  probe->bias -= rate * bias_slope / total;
}

static double accuracy_of(const Probe *probe, double **activations, const int *labels, int count) {
  int right = 0;
  for (int k = 0; k < count; k++) {
    if (predicts(probe, activations[k]) == (labels[k] == 1)) right++;
  }
  return (double)right / (double)count;
}

// Fit the probe, adding its loss to the chart every `every` epochs.
static void train(Probe *probe, double **activations, const int *labels, int count, double rate, int epochs, int every,
                  AvPlot *chart, const char *name) {
  av_plot_add(chart, name, 0, probe_loss(probe, activations, labels, count));
  for (int epoch = 1; epoch <= epochs; epoch++) {
    probe_step(probe, activations, labels, count, rate);
    if (epoch % every == 0 || epoch == epochs) av_plot_add(chart, name, epoch, probe_loss(probe, activations, labels, count));
  }
}

// A share as a whole percentage, rounded half away from zero.
static int percent(double share) {
  const double scaled = share * 100.0;
  return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
}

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

// The cosine of the angle between two directions; 0 if either has no length.
static double cosine(const double *a, const double *b, int n) {
  double dot = 0.0;
  double a_square = 0.0;
  double b_square = 0.0;
  for (int i = 0; i < n; i++) {
    dot += a[i] * b[i];
    a_square += a[i] * a[i];
    b_square += b[i] * b[i];
  }
  const double length = square_root(a_square) * square_root(b_square);
  return length > 0.0 ? dot / length : 0.0;
}

// Points spread evenly over the square from -1 to 1.
static double **make_points(AvPrng *prng, int count) {
  double **points = AV_NEW(double *, count);
  for (int n = 0; n < count; n++) {
    const double first = av_prng_next_double(prng);
    const double second = av_prng_next_double(prng);
    points[n] = AV_NEW(double, 2);
    points[n][0] = 2.0 * first - 1.0;
    points[n][1] = 2.0 * second - 1.0;
  }
  return points;
}

// The same labels dealt out to the points at random: the control task.
static int *shuffled(const int *labels, int count, AvPrng *prng) {
  int *copy = AV_NEW(int, count);
  for (int k = 0; k < count; k++) copy[k] = labels[k];
  av_prng_shuffle(prng, copy, count);
  return copy;
}

// Mark the held-out points this probe gets wrong, and clear the marks of the probe before.
static void show_mistakes(const Probe *probe, double **activations, const int *labels, AvPlane *plane, const int *dots,
                          int count) {
  AvInts wrong = {0};
  for (int k = 0; k < count; k++) {
    if (predicts(probe, activations[k]) != (labels[k] == 1)) av_push(&wrong, dots[k]);
  }
  av_plane_mark_all(plane, dots, count, "idle");
  if (wrong.len > 0) av_plane_mark_all(plane, wrong.items, wrong.len, "target");
}

// One layer's activations for every point.
static double **layer_of(double ***activations, int count, int layer) {
  double **values = AV_NEW(double *, count);
  for (int k = 0; k < count; k++) values[k] = activations[k][layer];
  return values;
}

static void run(const AvJson *input, AvTracer *t) {
  const Network network = new_network(av_get(input, "layers"));
  const char *kind = av_get_str(input, "property");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int ntrain = (int)av_get_int(input, "train");
  double **train_points = make_points(&prng, ntrain);
  const int ntest = (int)av_get_int(input, "held_out");
  double **test_points = make_points(&prng, ntest);
  int *train_labels = AV_NEW(int, ntrain);
  for (int k = 0; k < ntrain; k++) train_labels[k] = has_property(kind, train_points[k]) ? 1 : 0;
  int *test_labels = AV_NEW(int, ntest);
  for (int k = 0; k < ntest; k++) test_labels[k] = has_property(kind, test_points[k]) ? 1 : 0;
  const int *control_train = shuffled(train_labels, ntrain, &prng);
  const int *control_test = shuffled(test_labels, ntest, &prng);
  double ***train_activations = AV_NEW(double **, ntrain);
  for (int k = 0; k < ntrain; k++) train_activations[k] = activations_of(&network, train_points[k]);
  double ***test_activations = AV_NEW(double **, ntest);
  for (int k = 0; k < ntest; k++) test_activations[k] = activations_of(&network, test_points[k]);
  av_legend(t, "target", "Probe wrong");
  av_legend(t, "done", "Read by the probe");

  const int depth = network.depth;
  int *sizes = AV_NEW(int, depth + 1);
  sizes[0] = 2;
  for (int k = 0; k < depth; k++) sizes[k + 1] = network.rows[k];
  const int noutputs = av_len(av_get(input, "outputs"));
  const char **outputs = av_as_strs(av_get(input, "outputs"));
  AvNet *net = av_net(t, "network", sizes, depth + 1, ((const char *[]){"x", "y"}), 2, outputs, noutputs);
  for (int k = 0; k < depth; k++) {
    av_net_set_weights(net, k + 1, network.weights[k], network.rows[k], network.cols[k], network.biases[k]);
  }
  av_net_activate(net, 0, test_points[0], 2);
  for (int k = 0; k < depth; k++) av_net_activate(net, k + 1, test_activations[0][k], network.rows[k]);
  AvPlane *plane = av_plane(t, "held-out points", av_get(input, "plane"));
  int *dots = AV_NEW(int, ntest);
  for (int k = 0; k < ntest; k++) {
    dots[k] = av_plane_add_labelled(plane, test_points[k][0], test_points[k][1], NULL, test_labels[k] == 1 ? "diamond" : "dot");
  }
  av_set(t, "property", av_str(kind));
  av_notef(t, "Diamonds have the property '%s', dots do not; the probes never train on these points", kind);

  const int nprobed = av_len(av_get(input, "probed"));
  const int *probed = av_as_ints(av_get(input, "probed"));
  const char **names = AV_NEW(const char *, nprobed);
  for (int at = 0; at < nprobed; at++) names[at] = av_format("layer %d", probed[at]);
  const char **series = AV_NEW(const char *, 2 * nprobed);
  for (int at = 0; at < nprobed; at++) series[at] = names[at];
  for (int at = 0; at < nprobed; at++) series[nprobed + at] = av_format("%s shuffled", names[at]);
  AvPlot *chart = av_plot(t, "probe loss", series, 2 * nprobed, "epoch", "loss on the training points");
  AvGrid *table = av_table(t, "accuracy", names, nprobed,
                           ((const char *[]){"train %", "held-out %", "shuffled train %", "shuffled held-out %"}), 4);
  const double rate = av_get_real(input, "rate");
  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  int *held_out = AV_NEW(int, nprobed);
  int *memorised = AV_NEW(int, nprobed);
  int overlap = 0;
  bool compared = false;  // whether the last probe could be compared with the output weights
  for (int at = 0; at < nprobed; at++) {
    const int row = at;
    const int layer = probed[at] - 1;
    double **inputs = layer_of(train_activations, ntrain, layer);
    double **tests = layer_of(test_activations, ntest, layer);
    const int width = network.rows[layer];

    Probe probe = new_probe(width);
    train(&probe, inputs, train_labels, ntrain, rate, epochs, every, chart, names[at]);
    av_grid_set(table, row, 0, percent(accuracy_of(&probe, inputs, train_labels, ntrain)));
    const int accuracy = percent(accuracy_of(&probe, tests, test_labels, ntest));
    av_grid_set(table, row, 1, accuracy);
    show_mistakes(&probe, tests, test_labels, plane, dots, ntest);
    held_out[at] = accuracy;
    if (accuracy >= READABLE) av_grid_mark(table, row, 1, "done");

    // The control: the same activations, the same number of each label, but no rule joining them.
    Probe control = new_probe(width);
    train(&control, inputs, control_train, ntrain, rate, epochs, every, chart, series[nprobed + at]);
    const int fitted = percent(accuracy_of(&control, inputs, control_train, ntrain));
    av_grid_set(table, row, 2, fitted);
    av_grid_set(table, row, 3, percent(accuracy_of(&control, tests, control_test, ntest)));
    memorised[at] = fitted;

    if (layer + 1 == depth - 1 && network.rows[depth - 1] == 1 && accuracy >= READABLE) {
      // The output is a weighted sum of this layer: does it read along the direction the probe found?
      overlap = percent(cosine(probe.weights, network.weights[depth - 1], width));
      compared = true;
    }
  }

  int best = 0;
  int worst = held_out[0];
  for (int row = 0; row < nprobed; row++) {
    if (held_out[row] > held_out[best]) best = row;
    if (held_out[row] < worst) worst = held_out[row];
  }
  if (memorised[best] >= READABLE) {
    av_notef(t, "The same probe fits %d%% of shuffled labels on its training points: a high training accuracy proves nothing here",
             memorised[best]);
  } else if (held_out[best] < READABLE) {
    av_notef(t, "No probe here reads '%s' (%d%% held out at best): a probe finds only what is laid out along a line", kind,
             held_out[best]);
  } else if (worst >= READABLE) {
    av_notef(t, "'%s' can be read with a straight cut at every layer probed", kind);
  } else {
    av_notef(t, "'%s' can be read with a straight cut at %s (%d%%); the other probes fall short", kind, names[best],
             held_out[best]);
  }
  if (compared) {
    av_set(t, "probe along output weights %", av_int(overlap));
    if (-50 < overlap && overlap < 50) {
      av_notef(t, "The output's weights are almost at right angles to the probe's (%d%%): readable here, but the output does not read along this direction",
               overlap);
    } else {
      av_notef(t, "The output's weights run along the probe's direction (%d%%): the network computes its answer along it",
               overlap);
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/linear-probe", run);
