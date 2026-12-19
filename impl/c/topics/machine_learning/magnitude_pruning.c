// Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//
// A small network is trained on points of the plane. Each round removes the weights smallest in size until a
// given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
// ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
// before any training ("rewound"), once with fresh random values, and trains each from there.
#include "algoviz/topic.h"

enum { PARTS = 3 };  // weights per hidden neuron: from x, from y, and to the output

typedef struct {
  double x, y, target;
} Point;

// The task: which points of the square from -1 to 1 are class 1.
static int label(const char *rule, double x, double y) {
  if (strcmp(rule, "band") == 0) return -0.4 < x && x < 0.4 ? 1 : 0;
  if (strcmp(rule, "circle") == 0) return x * x + y * y < 0.45 ? 1 : 0;
  return x > -0.2 && y > -0.2 ? 1 : 0;  // "corner"
}

// `count` points drawn evenly over the square, each with its class.
static Point *make_points(AvPrng *prng, int count, const char *rule) {
  Point *points = AV_NEW(Point, count > 0 ? count : 1);
  for (int n = 0; n < count; n++) {
    const double x = av_prng_next_double(prng) * 2.0 - 1.0;
    const double y = av_prng_next_double(prng) * 2.0 - 1.0;
    points[n] = (Point){x, y, (double)label(rule, x, y)};
  }
  return points;
}

// Two inputs, one hidden layer of tanh neurons, one sigmoid output.
//
// Weight k belongs to hidden neuron k / 3: part 0 comes from x, part 1 from y, part 2 goes to the output.
// Biases are never pruned. hidden_weights is hidden x 2, row-major.
typedef struct {
  int hidden;
  double *hidden_weights;
  double *hidden_biases;
  double *output_weights;
  double output_bias;
} Network;

static Network empty_network(int hidden) {
  return (Network){hidden, AV_NEW(double, 2 * hidden), AV_NEW(double, hidden), AV_NEW(double, hidden), 0.0};
}

static Network copy_network(const Network *network) {
  Network copy = empty_network(network->hidden);
  for (int j = 0; j < network->hidden; j++) {
    copy.hidden_weights[2 * j] = network->hidden_weights[2 * j];
    copy.hidden_weights[2 * j + 1] = network->hidden_weights[2 * j + 1];
    copy.hidden_biases[j] = network->hidden_biases[j];
    copy.output_weights[j] = network->output_weights[j];
  }
  copy.output_bias = network->output_bias;
  return copy;
}

static int size_of(const Network *network) { return PARTS * network->hidden; }

static double weight(const Network *network, int k) {
  const int j = k / PARTS;
  return k % PARTS == 2 ? network->output_weights[j] : network->hidden_weights[2 * j + k % PARTS];
}

static void set_weight(Network *network, int k, double value) {
  const int j = k / PARTS;
  if (k % PARTS == 2) {
    network->output_weights[j] = value;
  } else {
    network->hidden_weights[2 * j + k % PARTS] = value;
  }
}

static void hidden_outputs(const Network *network, double x, double y, double *outputs) {
  for (int j = 0; j < network->hidden; j++) {
    outputs[j] = av_tanh(network->hidden_biases[j] + network->hidden_weights[2 * j] * x + network->hidden_weights[2 * j + 1] * y);
  }
}

// The probability the network gives to class 1.
static double predict(const Network *network, double x, double y, double *hidden) {
  hidden_outputs(network, x, y, hidden);
  double total = network->output_bias;
  for (int j = 0; j < network->hidden; j++) total += network->output_weights[j] * hidden[j];
  return av_sigmoid(total);
}

// Weights drawn evenly from -1 to 1, biases at zero.
static Network random_network(int hidden, AvPrng *prng) {
  Network network = empty_network(hidden);
  for (int j = 0; j < hidden; j++) {
    const double from_x = av_prng_next_double(prng) * 2.0 - 1.0;
    const double from_y = av_prng_next_double(prng) * 2.0 - 1.0;
    network.hidden_weights[2 * j] = from_x;
    network.hidden_weights[2 * j + 1] = from_y;
  }
  for (int j = 0; j < hidden; j++) network.output_weights[j] = av_prng_next_double(prng) * 2.0 - 1.0;
  return network;
}

// Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated.
static void train(Network *network, const bool *alive, const Point *points, int count, int epochs, double rate) {
  const int hidden = network->hidden;
  double *slopes = AV_NEW(double, size_of(network));
  double *bias_slopes = AV_NEW(double, hidden);
  double *values = AV_NEW(double, hidden);
  for (int epoch = 0; epoch < epochs; epoch++) {
    for (int k = 0; k < size_of(network); k++) slopes[k] = 0.0;
    for (int j = 0; j < hidden; j++) bias_slopes[j] = 0.0;
    double output_bias_slope = 0.0;
    for (int n = 0; n < count; n++) {
      const Point p = points[n];
      hidden_outputs(network, p.x, p.y, values);
      double total = network->output_bias;
      for (int j = 0; j < hidden; j++) total += network->output_weights[j] * values[j];
      const double error = av_sigmoid(total) - p.target;
      output_bias_slope += error;
      for (int j = 0; j < hidden; j++) {
        slopes[PARTS * j + 2] += error * values[j];
        const double back = error * network->output_weights[j] * (1.0 - values[j] * values[j]);
        slopes[PARTS * j] += back * p.x;
        slopes[PARTS * j + 1] += back * p.y;
        bias_slopes[j] += back;
      }
    }
    const double total = (double)count;
    for (int k = 0; k < size_of(network); k++) {
      if (alive[k]) set_weight(network, k, weight(network, k) - rate * slopes[k] / total);
    }
    for (int j = 0; j < hidden; j++) network->hidden_biases[j] -= rate * bias_slopes[j] / total;
    network->output_bias -= rate * output_bias_slope / total;
  }
}

// The percentage of points the network puts in the right class.
static int accuracy(const Network *network, const Point *points, int count) {
  double *hidden = AV_NEW(double, network->hidden);
  int right = 0;
  for (int n = 0; n < count; n++) {
    if ((predict(network, points[n].x, points[n].y, hidden) >= 0.5) == (points[n].target == 1.0)) right++;
  }
  return 100 * right / count;
}

typedef struct {
  double size;
  int index;
} Survivor;

static int by_size(const void *a, const void *b) {
  const Survivor *p = a;
  const Survivor *q = b;
  if (p->size != q->size) return p->size < q->size ? -1 : 1;
  return (p->index > q->index) - (p->index < q->index);
}

// Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left.
static int prune(Network *network, bool *alive, int keep) {
  Survivor *survivors = AV_NEW(Survivor, size_of(network));
  int count = 0;
  for (int k = 0; k < size_of(network); k++) {
    if (alive[k]) survivors[count++] = (Survivor){fabs(weight(network, k)), k};
  }
  av_sort(survivors, count, sizeof survivors[0], by_size);
  int removed = 0;
  for (int i = 0; i < count - keep; i++) {
    const int k = survivors[i].index;
    alive[k] = false;
    set_weight(network, k, 0.0);
    removed++;
  }
  return removed;
}

// A copy of the network with the removed weights set to zero.
static Network masked(const Network *network, const bool *alive) {
  Network copy = copy_network(network);
  for (int k = 0; k < size_of(&copy); k++) {
    if (!alive[k]) set_weight(&copy, k, 0.0);
  }
  return copy;
}

typedef struct {
  const Network *network;
  double *hidden;
} FieldContext;

static double field(void *context, double x, double y) {
  const FieldContext *c = context;
  return predict(c->network, x, y, c->hidden);
}

// Draw the weights (a removed one is a faint zero) and the network's output over the plane.
static void show(const Network *network, AvNet *view, AvPlane *plane) {
  av_net_set_weights(view, 1, network->hidden_weights, network->hidden, 2, network->hidden_biases);
  av_net_set_weights(view, 2, network->output_weights, 1, network->hidden, &network->output_bias);
  FieldContext context = {network, AV_NEW(double, network->hidden)};
  av_plane_field_scaled(plane, 21, 21, field, &context, false, 0.0, 1.0);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const char *rule = av_get_str(input, "rule");
  const int ntrain = (int)av_get_int(input, "train");
  const Point *training = make_points(&prng, ntrain, rule);
  const int test_count = (int)av_get_int(input, "test");
  const Point *test = make_points(&prng, test_count, rule);
  const int hidden = (int)av_get_int(input, "hidden");
  const int epochs = (int)av_get_int(input, "epochs");
  const double rate = av_get_real(input, "rate");
  Network network = random_network(hidden, &prng);
  const Network start = copy_network(&network);  // the values every weight had before training, kept for rewinding
  const int total = size_of(&network);
  bool *alive = AV_NEW(bool, total);
  for (int k = 0; k < total; k++) alive[k] = true;

  av_legend(t, "done", "Rewound beats a fresh start");
  av_legend(t, "rejected", "No better than the commoner class");
  AvNet *view = av_net(t, "network", ((int[]){2, hidden, 1}), 3, ((const char *[]){"x", "y"}), 2,
                       ((const char *[]){"class 1"}), 1);
  AvPlane *plane = av_plane(t, "output", av_get(input, "plane"));
  for (int n = 0; n < ntrain; n++) {
    const int dot = av_plane_add(plane, training[n].x, training[n].y);
    av_plane_group(plane, dot, (int)training[n].target);
  }
  const int nrounds = av_len(av_get(input, "rounds"));
  const int *rounds = av_as_ints(av_get(input, "rounds"));
  const char **rows = AV_NEW(const char *, nrounds + 1);
  rows[0] = "dense";
  for (int r = 0; r < nrounds; r++) rows[r + 1] = av_format("%d%% removed", rounds[r]);
  AvGrid *table = av_table(t, "rounds", rows, nrounds + 1,
                           ((const char *[]){"weights", "pruned", "retrained", "rewound", "fresh start"}), 5);
  AvPlot *chart = av_plot_with(t, "test accuracy", ((const char *[]){"pruned", "retrained", "rewound", "fresh start"}), 4,
                               "% of weights removed", "test accuracy %", ((AvPlotOptions){.y_min = 0, .y_max = 100}));
  int ones = 0;
  for (int n = 0; n < test_count; n++) {
    if (test[n].target == 1.0) ones++;
  }
  const int commoner = ones > test_count - ones ? ones : test_count - ones;
  const int majority = 100 * commoner / test_count;
  av_plot_reference(chart, "always the commoner class", majority);

  train(&network, alive, training, ntrain, epochs, rate);
  const int dense = accuracy(&network, test, test_count);
  show(&network, view, plane);
  av_grid_set(table, 0, 0, total);
  av_grid_set(table, 0, 1, dense);
  av_plot_reference(chart, "dense", dense);
  av_notef(t, "The dense network after %d epochs: %d weights, %d%% right on %d test points", epochs, total, dense,
           test_count);

  int best_gap = 0;
  int best_round = 0;
  int keep = total;
  for (int r = 0; r < nrounds; r++) {
    const int row = r + 1;
    const int share = rounds[r];
    keep = total - (total * share + 50) / 100;
    const int removed = prune(&network, alive, keep);
    av_set(t, "weights left", av_int(keep));
    show(&network, view, plane);
    const int pruned = accuracy(&network, test, test_count);
    av_grid_set(table, row, 0, keep);
    av_grid_set(table, row, 1, pruned);
    av_plot_add(chart, "pruned", share, pruned);
    av_notef(t, "Remove the %d smallest weights: %d of %d are left, and without retraining %d%% are right", removed, keep,
             total, pruned);

    train(&network, alive, training, ntrain, (int)av_get_int(input, "retrain"), rate);
    show(&network, view, plane);
    const int retrained = accuracy(&network, test, test_count);
    av_grid_set(table, row, 2, retrained);
    av_plot_add(chart, "retrained", share, retrained);

    // The lottery ticket check: the same mask, trained from the start.
    Network ticket = masked(&start, alive);
    av_net_set_weights(view, 1, ticket.hidden_weights, hidden, 2, ticket.hidden_biases);
    av_net_set_weights(view, 2, ticket.output_weights, 1, hidden, &ticket.output_bias);
    train(&ticket, alive, training, ntrain, epochs, rate);
    show(&ticket, view, plane);
    const int rewound = accuracy(&ticket, test, test_count);
    av_grid_set(table, row, 3, rewound);
    av_plot_add(chart, "rewound", share, rewound);

    const Network drawn = random_network(hidden, &prng);
    Network fresh = masked(&drawn, alive);
    av_net_set_weights(view, 1, fresh.hidden_weights, hidden, 2, fresh.hidden_biases);
    av_net_set_weights(view, 2, fresh.output_weights, 1, hidden, &fresh.output_bias);
    train(&fresh, alive, training, ntrain, epochs, rate);
    show(&fresh, view, plane);
    const int restarted = accuracy(&fresh, test, test_count);
    av_grid_set(table, row, 4, restarted);
    av_plot_add(chart, "fresh start", share, restarted);
    if (rewound - restarted > best_gap) {
      best_gap = rewound - restarted;
      best_round = row;
    }
    av_notef(t, "Retrained, the pruned network gets %d%%. The same %d connections trained from the start: %d%% with their original starting values, %d%% with fresh ones",
             retrained, keep, rewound, restarted);
    show(&network, view, plane);
  }

  if (best_gap >= 5) {
    av_grid_mark(table, best_round, 3, "done");
    av_notef(t, "At %s the rewound ticket beats a fresh start by %d points: here the starting values matter, not only which connections survive",
             rows[best_round], best_gap);
  } else {
    av_note(t, "Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was "
               "learnt");
  }
  const int last = nrounds;
  if (av_grid_value(table, last, 2) <= majority + 2) {
    av_grid_mark(table, last, 2, "rejected");
    av_notef(t, "With %d weights left even retraining does no better than always answering the commoner class (%d%%): too much was removed",
             keep, majority);
  }
}

ALGOVIZ_TOPIC("machine-learning/magnitude-pruning", run);
