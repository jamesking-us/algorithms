// Residual connections and normalisation: what lets a deep, narrow network train at all.
//
// One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
// h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
// the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
// momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
//
// Vectors of one layer hold `width` numbers; a layer's weights are width x width, row-major: w[j * width + i].
#include "algoviz/topic.h"

static const double LIMIT = 10000.0;  // a loss above this (or not a number) means training has blown up
static const double FITTED = 0.02;    // a loss below this counts as having fitted the curve
enum { STARVED = 5 };  // a first layer whose bar is this low (percent of the largest) gets next to no error signal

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

// What one forward pass leaves behind: the signal after each layer, and each layer's input and output.
typedef struct {
  double **streams;   // streams[k] is the signal entering layer k; the last one feeds the output
  double *sizes;      // the size each layer divided its input by (1 unless normalising)
  double **reads;     // what each layer read
  double **branches;  // what each layer computed
  double output;
} Pass;

static double **new_rows(int rows, int cols) {
  double **m = AV_NEW(double *, rows);
  for (int r = 0; r < rows; r++) m[r] = AV_NEW(double, cols);
  return m;
}

// One number in, `depth` layers of `width` units, one number out.
typedef struct {
  int depth;
  int width;
  const char *wiring;
  double *w_in;
  double *b_in;
  double **weights;
  double **biases;
  double *w_out;
  double b_out;
  // One velocity per parameter, for momentum.
  double *v_w_in;
  double *v_b_in;
  double **v_weights;
  double **v_biases;
  double *v_w_out;
  double v_b_out;
} DeepNetwork;

static DeepNetwork new_network(int depth, int width, const char *wiring, AvPrng *prng, double scale) {
  DeepNetwork net = {depth,
                     width,
                     wiring,
                     AV_NEW(double, width),
                     AV_NEW(double, width),
                     new_rows(depth, width * width),
                     new_rows(depth, width),
                     AV_NEW(double, width),
                     0.0,
                     AV_NEW(double, width),
                     AV_NEW(double, width),
                     new_rows(depth, width * width),
                     new_rows(depth, width),
                     AV_NEW(double, width),
                     0.0};
  for (int i = 0; i < width; i++) net.w_in[i] = av_prng_next_gaussian(prng);
  for (int layer = 0; layer < depth; layer++) {
    for (int j = 0; j < width; j++) {
      for (int i = 0; i < width; i++) {
        const double draw = av_prng_next_gaussian(prng);
        net.weights[layer][j * width + i] = draw * scale;
      }
    }
  }
  for (int i = 0; i < width; i++) {
    const double draw = av_prng_next_gaussian(prng);
    net.w_out[i] = draw * 0.5;
  }
  return net;
}

static Pass new_pass(const DeepNetwork *net) {
  return (Pass){new_rows(net->depth + 1, net->width), AV_NEW(double, net->depth), new_rows(net->depth, net->width),
                new_rows(net->depth, net->width), 0.0};
}

// Run one input through the network, keeping what the backward pass will need, in `run`.
static void forward(const DeepNetwork *net, double x, Pass *run) {
  const int width = net->width;
  double *h = run->streams[0];
  for (int i = 0; i < width; i++) h[i] = net->w_in[i] * x + net->b_in[i];
  for (int layer = 0; layer < net->depth; layer++) {
    double size = 1.0;
    double *read = run->reads[layer];
    for (int i = 0; i < width; i++) read[i] = h[i];
    if (strcmp(net->wiring, "residual+norm") == 0) {
      double total = 0.0;
      for (int i = 0; i < width; i++) total += h[i] * h[i];
      size = square_root(total / (double)width + 1e-6);
      for (int i = 0; i < width; i++) read[i] = h[i] / size;
    }
    double *branch = run->branches[layer];
    for (int j = 0; j < width; j++) {
      double total = net->biases[layer][j];
      for (int i = 0; i < width; i++) total += net->weights[layer][j * width + i] * read[i];
      branch[j] = total > 0.0 ? total : 0.0;
    }
    run->sizes[layer] = size;
    double *next = run->streams[layer + 1];
    if (strcmp(net->wiring, "plain") == 0) {
      for (int i = 0; i < width; i++) next[i] = branch[i];
    } else {
      for (int i = 0; i < width; i++) next[i] = h[i] + branch[i];
    }
    h = next;
  }
  double total = net->b_out;
  for (int i = 0; i < width; i++) total += net->w_out[i] * h[i];
  run->output = total;
}

// The slope of the loss for every parameter, summed over the examples, and the error signal per layer.
typedef struct {
  double *w_in;
  double *b_in;
  double **weights;
  double **biases;
  double *w_out;
  double b_out;
  double *signal;  // the mean size of the error arriving at each layer's units
  double loss;
} Slopes;

static Slopes new_slopes(int depth, int width) {
  return (Slopes){AV_NEW(double, width), AV_NEW(double, width), new_rows(depth, width * width), new_rows(depth, width),
                  AV_NEW(double, width), 0.0, AV_NEW(double, depth), 0.0};
}

static void zero_slopes(Slopes *slopes, int depth, int width) {
  for (int i = 0; i < width; i++) slopes->w_in[i] = slopes->b_in[i] = slopes->w_out[i] = 0.0;
  for (int layer = 0; layer < depth; layer++) {
    for (int k = 0; k < width * width; k++) slopes->weights[layer][k] = 0.0;
    for (int j = 0; j < width; j++) slopes->biases[layer][j] = 0.0;
    slopes->signal[layer] = 0.0;
  }
  slopes->b_out = 0.0;
  slopes->loss = 0.0;
}

// Space the backward pass reuses from call to call.
typedef struct {
  Pass run;
  Slopes slopes;
  double *d_stream, *d_branch, *d_read;
} Work;

// Backpropagation over all the examples: the mean squared error and its slope for every parameter.
static const Slopes *backward(const DeepNetwork *net, const double *xs, const double *ys, int n, Work *work) {
  Slopes *slopes = &work->slopes;
  zero_slopes(slopes, net->depth, net->width);
  const double count = (double)n;
  const int width = net->width;
  const double units = (double)width;
  const bool plain = strcmp(net->wiring, "plain") == 0;
  const bool norm = strcmp(net->wiring, "residual+norm") == 0;
  Pass *run = &work->run;
  double *d_stream = work->d_stream;  // the slope of the loss for the signal leaving the current layer
  double *d_branch = work->d_branch;
  double *d_read = work->d_read;
  for (int k = 0; k < n; k++) {
    forward(net, xs[k], run);
    const double error = run->output - ys[k];
    slopes->loss += error * error / count;
    const double d_out = 2.0 * error / count;
    slopes->b_out += d_out;
    const double *last = run->streams[net->depth];
    for (int i = 0; i < width; i++) {
      slopes->w_out[i] += d_out * last[i];
      d_stream[i] = d_out * net->w_out[i];
    }
    for (int layer = net->depth; layer-- > 0;) {
      // Through the ReLU: a unit that is switched off passes nothing back.
      for (int j = 0; j < width; j++) d_branch[j] = run->branches[layer][j] > 0.0 ? d_stream[j] : 0.0;
      for (int i = 0; i < width; i++) d_read[i] = 0.0;
      for (int j = 0; j < width; j++) {
        slopes->signal[layer] += fabs(d_branch[j]) / units;
        slopes->biases[layer][j] += d_branch[j];
        for (int i = 0; i < width; i++) {
          slopes->weights[layer][j * width + i] += d_branch[j] * run->reads[layer][i];
          d_read[i] += d_branch[j] * net->weights[layer][j * width + i];
        }
      }
      if (norm) {
        // Through h / rms(h): the part of the slope along h itself is removed.
        const double *h = run->streams[layer];
        const double size = run->sizes[layer];
        double along = 0.0;
        for (int i = 0; i < width; i++) along += d_read[i] * h[i];
        for (int i = 0; i < width; i++) d_read[i] = d_read[i] / size - h[i] * along / (units * size * size * size);
      }
      if (plain) {
        for (int i = 0; i < width; i++) d_stream[i] = d_read[i];
      } else {
        // The skip connection: the slope passes straight through, and the layer's own share is added.
        for (int i = 0; i < width; i++) d_stream[i] = d_stream[i] + d_read[i];
      }
    }
    for (int i = 0; i < width; i++) {
      slopes->w_in[i] += d_stream[i] * xs[k];
      slopes->b_in[i] += d_stream[i];
    }
  }
  return slopes;
}

// One step of gradient descent with momentum on every parameter.
static void update(DeepNetwork *net, const Slopes *slopes, double rate, double momentum) {
  const int width = net->width;
  for (int i = 0; i < width; i++) {
    net->v_w_in[i] = momentum * net->v_w_in[i] - rate * slopes->w_in[i];
    net->w_in[i] += net->v_w_in[i];
    net->v_b_in[i] = momentum * net->v_b_in[i] - rate * slopes->b_in[i];
    net->b_in[i] += net->v_b_in[i];
    net->v_w_out[i] = momentum * net->v_w_out[i] - rate * slopes->w_out[i];
    net->w_out[i] += net->v_w_out[i];
  }
  net->v_b_out = momentum * net->v_b_out - rate * slopes->b_out;
  net->b_out += net->v_b_out;
  for (int layer = 0; layer < net->depth; layer++) {
    for (int j = 0; j < width; j++) {
      net->v_biases[layer][j] = momentum * net->v_biases[layer][j] - rate * slopes->biases[layer][j];
      net->biases[layer][j] += net->v_biases[layer][j];
      for (int i = 0; i < width; i++) {
        const int at = j * width + i;
        net->v_weights[layer][at] = momentum * net->v_weights[layer][at] - rate * slopes->weights[layer][at];
        net->weights[layer][at] += net->v_weights[layer][at];
      }
    }
  }
}

// The mean size of the signal leaving the last layer, as a percentage of its size entering the first.
static int forward_growth(const DeepNetwork *net, const double *xs, int n, Pass *run) {
  double first = 0.0;
  double last = 0.0;
  for (int k = 0; k < n; k++) {
    forward(net, xs[k], run);
    for (int i = 0; i < net->width; i++) {
      first += fabs(run->streams[0][i]);
      last += fabs(run->streams[net->depth][i]);
    }
  }
  if (first == 0.0) return 0;
  return (int)(last / first * 100.0 + 0.5);
}

// Each layer's error signal as a percentage of the largest; only the bars that change are rewritten.
static void show_signal(const double *signal, int depth, AvArray *bars) {
  double largest = 0.0;
  for (int layer = 0; layer < depth; layer++) {
    if (signal[layer] > largest) largest = signal[layer];
  }
  for (int layer = 0; layer < depth; layer++) {
    const int share = largest > 0.0 ? (int)(signal[layer] / largest * 100.0 + 0.5) : 0;
    if (av_array_peek(bars, layer) != share) av_array_set(bars, layer, share);
  }
}

static double clamp(double value, double low, double high) { return value < low ? low : value > high ? high : value; }

static void run(const AvJson *input, AvTracer *t) {
  const int depth = (int)av_get_int(input, "depth");
  const char *wiring = av_get_str(input, "wiring");
  const int count = (int)av_get_int(input, "points");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  DeepNetwork net = new_network(depth, (int)av_get_int(input, "width"), wiring, &prng, av_get_real(input, "start"));
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  for (int k = 0; k < count; k++) {
    xs[k] = -1.0 + 2.0 * k / (count - 1);
    ys[k] = av_sin(AV_PI * xs[k]);
  }
  Work work = {new_pass(&net), new_slopes(depth, net.width), AV_NEW(double, net.width), AV_NEW(double, net.width),
               AV_NEW(double, net.width)};

  av_legend(t, "target", "The network's curve");
  AvPlane *plane = av_plane(t, "fit", av_get(input, "plane"));
  const double low = av_plane_y_min(plane);
  const double high = av_plane_y_max(plane);
  for (int k = 0; k < count; k++) av_plane_add(plane, xs[k], ys[k]);
  AvArray *bars = av_array(t, "error signal per layer", AV_NEW(int, depth), depth);
  av_array_pointer(bars, "nearest the input", 0);
  av_array_pointer(bars, "nearest the output", depth - 1);
  const int epochs = (int)av_get_int(input, "epochs");
  AvPlot *chart = av_plot(t, "loss", ((const char *[]){"loss", "fitted below this"}), 2, "epoch", "mean squared error");
  av_plot_add(chart, "fitted below this", 0, FITTED);
  av_plot_add(chart, "fitted below this", epochs, FITTED);
  const double rate = av_get_real(input, "rate");
  const double momentum = av_get_real(input, "momentum");
  av_set(t, "wiring", av_str(wiring));
  av_set(t, "rate", av_real(rate));
  const int growth = forward_growth(&net, xs, count, &work.run);
  av_set(t, "signal after the last layer, % of the first", av_int(growth));
  if (growth <= 2 && strcmp(wiring, "plain") == 0) {
    av_note(t, "The signal has all but faded out by the last layer; the error signal fades the same way on its way back");
  } else if (growth >= 300 && strcmp(wiring, "residual") == 0) {
    av_note(t, "Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error "
               "coming back");
  } else if (strcmp(wiring, "residual+norm") == 0) {
    av_note(t, "Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal");
  }

  const int every = (int)av_get_int(input, "every");
  double first_loss = 0.0;
  double last_loss = 0.0;
  int silent = 0;  // layers that no error signal entered at all in the last pass
  double *curve = AV_NEW(double, 2 * count);
  for (int epoch = 0; epoch <= epochs; epoch++) {
    const Slopes *slopes = backward(&net, xs, ys, count, &work);
    if (!(slopes->loss <= LIMIT)) {
      av_set(t, "epoch", av_int(epoch));
      av_notef(t, "The loss has passed %d at epoch %d: the steps are throwing the weights further out each time",
               (int)LIMIT, epoch);
      return;
    }
    if (epoch == 0) first_loss = slopes->loss;
    last_loss = slopes->loss;
    silent = 0;
    for (int layer = 0; layer < depth; layer++) {
      if (slopes->signal[layer] == 0.0) silent++;
    }
    if (epoch % every == 0 || epoch == epochs) {
      av_set(t, "epoch", av_int(epoch));
      av_set(t, "loss x 1000", av_int((int)(slopes->loss * 1000.0 + 0.5)));
      av_plot_add(chart, "loss", epoch, slopes->loss);
      show_signal(slopes->signal, depth, bars);
      Pass *run = &work.run;
      for (int k = 0; k < count; k++) {
        forward(&net, xs[k], run);
        curve[2 * k] = xs[k];
        curve[2 * k + 1] = clamp(run->output, low, high);
      }
      av_plane_path(plane, "curve", curve, count, false, "target");
    }
    if (epoch < epochs) update(&net, slopes, rate, momentum);
  }

  if (last_loss > 0.5 * first_loss && av_array_peek(bars, 0) <= STARVED) {
    av_note(t, "The loss has hardly moved: almost no error signal reaches the early layers, so they never learn");
  } else if (last_loss > 0.5 * first_loss) {
    av_note(t, "The loss has hardly moved in these epochs");
  } else if (last_loss < FITTED && silent > 0 && strcmp(wiring, "plain") != 0) {
    av_notef(t, "The curve is fitted. Layers with every unit switched off (the empty bars): %d of %d. The skip connection carries the signal past them",
             silent, depth);
  } else if (last_loss < FITTED) {
    av_note(t, "The curve is fitted");
  } else {
    av_note(t, "The loss has fallen, but the curve is not fitted yet");
  }
}

ALGOVIZ_TOPIC("machine-learning/residual-connections", run);
