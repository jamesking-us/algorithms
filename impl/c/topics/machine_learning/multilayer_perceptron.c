// A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.
#include "algoviz/topic.h"

typedef struct {
  double x, y, target;
} Example;

// Two inputs, one hidden layer of tanh neurons and a single sigmoid output.
typedef struct {
  int hidden;
  double *hidden_weights;  // hidden x 2, row-major: hidden_weights[j * 2 + i] connects input i to hidden neuron j
  double *hidden_biases;
  double *output_weights;
  double output_bias;
} Network;

static Network new_network(int hidden, AvPrng *prng) {
  // Start from random weights between -2 and 2: equal weights would stay equal for ever.
  Network network = {hidden, AV_NEW(double, 2 * hidden), AV_NEW(double, hidden), AV_NEW(double, hidden), 0.0};
  for (int j = 0; j < hidden; j++) {
    network.hidden_weights[j * 2] = av_prng_next_double(prng) * 4.0 - 2.0;
    network.hidden_weights[j * 2 + 1] = av_prng_next_double(prng) * 4.0 - 2.0;
    network.hidden_biases[j] = av_prng_next_double(prng) * 4.0 - 2.0;
  }
  for (int j = 0; j < hidden; j++) network.output_weights[j] = av_prng_next_double(prng) * 4.0 - 2.0;
  network.output_bias = av_prng_next_double(prng) * 4.0 - 2.0;
  return network;
}

// What each hidden neuron outputs for one input: tanh of its weighted sum.
static void hidden_outputs(const Network *network, double x, double y, double *outputs) {
  for (int j = 0; j < network->hidden; j++) {
    outputs[j] = av_tanh(network->hidden_biases[j] + network->hidden_weights[j * 2] * x +
                         network->hidden_weights[j * 2 + 1] * y);
  }
}

// The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum.
static double output(const Network *network, const double *hidden) {
  double total = network->output_bias;
  for (int j = 0; j < network->hidden; j++) total += network->output_weights[j] * hidden[j];
  return av_sigmoid(total);
}

static double predict(const Network *network, double x, double y) {
  double hidden[64];
  hidden_outputs(network, x, y, hidden);
  return output(network, hidden);
}

// The network's answer as a field over the plane.
static double field(void *context, double x, double y) { return predict(context, x, y); }

// One step of gradient descent on one example.
static void train_step(Network *network, double x, double y, double target, double rate, AvNet *view) {
  const int n = network->hidden;
  // Forward pass: compute the output, layer by layer.
  av_net_clear(view);
  av_net_activate(view, 0, ((double[]){x, y}), 2);
  double hidden[64];
  hidden_outputs(network, x, y, hidden);
  av_net_activate(view, 1, hidden, n);
  const double out = output(network, hidden);
  av_net_activate(view, 2, ((double[]){out}), 1);

  // Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
  const double output_error = out - target;
  av_net_error(view, 2, ((double[]){output_error}), 1);
  // Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
  double hidden_errors[64];
  for (int j = 0; j < n; j++) {
    hidden_errors[j] = output_error * network->output_weights[j] * (1.0 - hidden[j] * hidden[j]);
  }
  av_net_error(view, 1, hidden_errors, n);

  // Update: move every weight against its share of the error.
  for (int j = 0; j < n; j++) network->output_weights[j] -= rate * output_error * hidden[j];
  network->output_bias -= rate * output_error;
  av_net_set_weights(view, 2, network->output_weights, 1, n, &network->output_bias);
  for (int j = 0; j < n; j++) {
    network->hidden_weights[j * 2] -= rate * hidden_errors[j] * x;
    network->hidden_weights[j * 2 + 1] -= rate * hidden_errors[j] * y;
    network->hidden_biases[j] -= rate * hidden_errors[j];
  }
  av_net_set_weights(view, 1, network->hidden_weights, n, 2, network->hidden_biases);
}

// Mean cross-entropy: small when confident and right, large when confident and wrong.
static double loss(const Network *network, const Example *examples, int count) {
  double total = 0.0;
  for (int k = 0; k < count; k++) {
    double out = predict(network, examples[k].x, examples[k].y);
    out = fmin(fmax(out, 1e-12), 1.0 - 1e-12);  // keep the logarithm finite when the network is certain
    if (examples[k].target == 1) {
      total -= av_log(out);
    } else {
      total -= av_log(1.0 - out);
    }
  }
  return total / count;
}

typedef struct {
  AvTracer *t;
  AvNet *view;
  AvPlane *surface;
  AvPlot *chart;
} Views;

// Show where training has got to: the weights, the loss, and the output for every possible input.
static void report(Network *network, const Example *examples, int count, int epoch, const Views *views) {
  av_set(views->t, "epoch", av_int(epoch));
  av_net_set_weights(views->view, 1, network->hidden_weights, network->hidden, 2, network->hidden_biases);
  av_net_set_weights(views->view, 2, network->output_weights, 1, network->hidden, &network->output_bias);
  av_plane_field(views->surface, 25, 25, field, network, false);
  av_plot_add(views->chart, "loss", epoch, loss(network, examples, count));
}

// Train for a number of epochs. Every step of the first is shown, then a report every few epochs.
static void train(Network *network, const Example *examples, int count, int epochs, double rate, int every,
                  const Views *views) {
  AvTracer *t = views->t;
  report(network, examples, count, 0, views);
  for (int epoch = 1; epoch <= epochs; epoch++) {
    for (int k = 0; k < count; k++) {
      train_step(network, examples[k].x, examples[k].y, examples[k].target, rate, views->view);
    }
    if (epoch == 1) {
      av_note(t, "Later epochs repeat exactly these steps. From here on only the results are shown");
      av_net_clear(views->view);
      av_pause(t);  // training goes on, but its steps are no longer recorded
    }
    if (epoch % every == 0 || epoch == epochs) {
      av_resume(t);
      report(network, examples, count, epoch, views);
      av_pause(t);
    }
  }
  av_resume(t);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "examples");
  const int count = av_len(given);
  Example *examples = AV_NEW(Example, count);
  for (int k = 0; k < count; k++) {
    const AvJson *example = av_at(given, k);
    examples[k] = (Example){av_at_real(example, 0), av_at_real(example, 1), av_at_real(example, 2)};
  }
  const int hidden = (int)av_get_int(input, "hidden");
  if (hidden > 64) av_fail("at most 64 hidden neurons");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Network network = new_network(hidden, &prng);
  const char *inputs[] = {"x", "y"};
  const char *outputs[] = {"class"};
  AvNet *view = av_net(t, "network", ((int[]){2, hidden, 1}), 3, inputs, 2, outputs, 1);
  AvPlane *surface = av_plane(t, "output", av_get(input, "plane"));
  int *points = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    const int point = av_plane_add(surface, examples[k].x, examples[k].y);
    av_plane_group(surface, point, (int)examples[k].target);
    points[k] = point;
  }
  const char *series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "loss");
  const Views views = {t, view, surface, chart};
  train(&network, examples, count, (int)av_get_int(input, "epochs"), av_get_real(input, "rate"),
        (int)av_get_int(input, "every"), &views);

  // Ask the trained network about each example in turn.
  for (int k = 0; k < count; k++) {
    const Example *example = &examples[k];
    av_net_clear(view);
    av_net_activate(view, 0, ((double[]){example->x, example->y}), 2);
    double hidden_values[64];
    hidden_outputs(&network, example->x, example->y, hidden_values);
    av_net_activate(view, 1, hidden_values, hidden);
    const double out = output(&network, hidden_values);
    av_net_activate(view, 2, ((double[]){out}), 1);
    av_plane_mark(surface, points[k], (out >= 0.5) == (example->target == 1) ? "done" : "rejected");
  }
}

ALGOVIZ_TOPIC("machine-learning/multilayer-perceptron", run);
