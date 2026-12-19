// Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.
#include <math.h>

#include "algoviz/topic.h"

// An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
//
// h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
// The same weights are used at every step: the hidden state is what carries the past.
typedef struct {
  int hidden;
  double *input_weights;
  double *recurrent_weights;  // hidden x hidden, row-major: [j * hidden + i]
  double *hidden_biases;
  double *output_weights;
  double output_bias;
} Network;

static Network make_network(int hidden, AvPrng *prng) {
  Network network = {hidden, AV_NEW(double, hidden), AV_NEW(double, hidden * hidden), AV_NEW(double, hidden),
                     AV_NEW(double, hidden), 0.0};
  // Small random weights between -1 and 1: equal weights would stay equal for ever.
  // recurrent_weights[j][i] connects neuron i at the step before to neuron j now.
  for (int j = 0; j < hidden; j++) {
    network.input_weights[j] = av_prng_next_double(prng) * 2.0 - 1.0;
    for (int i = 0; i < hidden; i++) network.recurrent_weights[j * hidden + i] = av_prng_next_double(prng) * 2.0 - 1.0;
    network.hidden_biases[j] = av_prng_next_double(prng) * 2.0 - 1.0;
  }
  for (int j = 0; j < hidden; j++) network.output_weights[j] = av_prng_next_double(prng) * 2.0 - 1.0;
  network.output_bias = av_prng_next_double(prng) * 2.0 - 1.0;
  return network;
}

// The new hidden state from the input and the state one step before.
static double *step(const Network *network, double x, const double *before) {
  const int h = network->hidden;
  double *state = AV_NEW(double, h);
  for (int j = 0; j < h; j++) {
    double total = network->hidden_biases[j] + network->input_weights[j] * x;
    for (int i = 0; i < h; i++) total += network->recurrent_weights[j * h + i] * before[i];
    state[j] = av_tanh(total);
  }
  return state;
}

static double output(const Network *network, const double *state) {
  double total = network->output_bias;
  for (int j = 0; j < network->hidden; j++) total += network->output_weights[j] * state[j];
  return total;
}

// The weights into the hidden layer as the picture draws them: from x first, then from each earlier state.
static const double *cell_weights(const Network *network) {
  const int h = network->hidden;
  double *rows = AV_NEW(double, h * (1 + h));
  for (int j = 0; j < h; j++) {
    rows[j * (1 + h)] = network->input_weights[j];
    for (int i = 0; i < h; i++) rows[j * (1 + h) + 1 + i] = network->recurrent_weights[j * h + i];
  }
  return rows;
}

static void show_weights(AvNet *view, const Network *network) {
  av_net_set_weights(view, 1, cell_weights(network), network->hidden, 1 + network->hidden, network->hidden_biases);
  av_net_set_weights(view, 2, network->output_weights, 1, network->hidden, &network->output_bias);
}

// Half the mean squared difference between output and target over the sequence.
static double loss(const Network *network, const double *xs, const double *targets, int count) {
  const double *state = AV_NEW(double, network->hidden);
  double total = 0.0;
  for (int t = 0; t < count; t++) {
    state = step(network, xs[t], state);
    const double difference = output(network, state) - targets[t];
    total += 0.5 * difference * difference;
  }
  return total / (double)count;
}

// Runs the network over the sequence and back again, showing each step on the picture and the tables.
typedef struct {
  Network *network;
  AvNet *view;
  AvGrid *sequence;  // rows: input, target, output, error; one column per step
  AvGrid *states;    // one row per hidden neuron; column 0 is the starting state
} Trainer;

// Unroll the network over the sequence. Fills the hidden states, h(0) first, and the outputs.
static void forward(Trainer *trainer, double **history, double *outputs) {
  const Network *network = trainer->network;
  const int hidden = network->hidden;
  history[0] = AV_NEW(double, hidden);
  for (int t = 0; t < av_grid_cols(trainer->sequence); t++) {
    const double x = av_grid_get_real(trainer->sequence, 0, t);
    double *inputs = AV_NEW(double, 1 + hidden);
    inputs[0] = x;
    for (int j = 0; j < hidden; j++) inputs[1 + j] = history[t][j];
    av_net_activate(trainer->view, 0, inputs, 1 + hidden);
    double *state = step(network, x, history[t]);
    av_net_activate(trainer->view, 1, state, hidden);
    for (int j = 0; j < hidden; j++) av_grid_set_real(trainer->states, j, t + 1, state[j]);
    const double y = output(network, state);
    av_net_activate(trainer->view, 2, &y, 1);
    av_grid_set_real(trainer->sequence, 2, t, y);
    history[t + 1] = state;
    outputs[t] = y;
  }
}

// Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.
//
// The blame stops at the start of every chunk of `chunk` steps (truncated backpropagation),
// so no weight is ever changed to help an output more than `chunk` - 1 steps later.
static void backward(Trainer *trainer, double *const *history, const double *outputs, const double *targets,
                     double rate, int chunk) {
  Network *network = trainer->network;
  const int h = network->hidden;
  const int steps = av_grid_cols(trainer->sequence);
  double *input_slope = AV_NEW(double, h);
  double *recurrent_slope = AV_NEW(double, h * h);
  double *bias_slope = AV_NEW(double, h);
  double *output_slope = AV_NEW(double, h);
  double output_bias_slope = 0.0;
  double *carried = AV_NEW(double, h);  // the blame passed back to h(t) from step t + 1
  for (int t = steps - 1; t >= 0; t--) {
    const double error = outputs[t] - targets[t];
    av_grid_set_real(trainer->sequence, 3, t, error);
    av_net_error(trainer->view, 2, &error, 1);
    const double *state = history[t + 1];
    const double *before = history[t];
    // Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
    double *blame = AV_NEW(double, h);
    for (int j = 0; j < h; j++) {
      blame[j] = (network->output_weights[j] * error + carried[j]) * (1.0 - state[j] * state[j]);
    }
    av_net_error(trainer->view, 1, blame, h);
    for (int j = 0; j < h; j++) {
      output_slope[j] += error * state[j];
      input_slope[j] += blame[j] * av_grid_real_value(trainer->sequence, 0, t);
      for (int i = 0; i < h; i++) recurrent_slope[j * h + i] += blame[j] * before[i];
      bias_slope[j] += blame[j];
    }
    output_bias_slope += error;
    // Pass the blame back to the state one step earlier, unless this step starts a chunk.
    if (t % chunk == 0) {
      carried = AV_NEW(double, h);
    } else {
      carried = AV_NEW(double, h);
      for (int i = 0; i < h; i++) {
        double total = 0.0;
        for (int j = 0; j < h; j++) total += network->recurrent_weights[j * h + i] * blame[j];
        carried[i] = total;
      }
    }
    double x_blame = 0.0;
    for (int j = 0; j < h; j++) x_blame += network->input_weights[j] * blame[j];
    double *back = AV_NEW(double, 1 + h);
    back[0] = x_blame;
    for (int i = 0; i < h; i++) back[1 + i] = carried[i];
    av_net_error(trainer->view, 0, back, 1 + h);
  }

  // Update: every weight moves against the average of its slopes over the sequence.
  const double scale = rate / steps;
  for (int j = 0; j < h; j++) {
    network->output_weights[j] -= scale * output_slope[j];
    network->input_weights[j] -= scale * input_slope[j];
    for (int i = 0; i < h; i++) network->recurrent_weights[j * h + i] -= scale * recurrent_slope[j * h + i];
    network->hidden_biases[j] -= scale * bias_slope[j];
  }
  network->output_bias -= scale * output_bias_slope;
  show_weights(trainer->view, network);
}

static void run(const AvJson *input, AvTracer *t) {
  // The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
  AvGrid *sequence = av_grid(t, "sequence", av_get(input, "sequence"));
  const int count = av_grid_cols(sequence);
  double *xs = AV_NEW(double, count);
  double *targets = AV_NEW(double, count);
  for (int k = 0; k < count; k++) xs[k] = av_grid_real_value(sequence, 0, k);
  for (int k = 0; k < count; k++) targets[k] = av_grid_real_value(sequence, 1, k);
  const int hidden = (int)av_get_int(input, "hidden");
  const int chunk = (int)av_get_int(input, "chunk");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Network network = make_network(hidden, &prng);

  const char **neurons = AV_NEW(const char *, hidden);
  for (int j = 0; j < hidden; j++) neurons[j] = av_format("h%d", j + 1);
  const char **steps = AV_NEW(const char *, count + 1);
  for (int k = 0; k <= count; k++) steps[k] = av_format("%d", k);
  AvGrid *states = av_table(t, "hidden state", neurons, hidden, steps, count + 1);
  for (int j = 0; j < hidden; j++) av_grid_set_real(states, j, 0, 0.0);
  const char **inputs = AV_NEW(const char *, 1 + hidden);
  inputs[0] = "x";
  for (int j = 0; j < hidden; j++) inputs[1 + j] = av_format("h%d before", j + 1);
  static const char *const outputs_names[] = {"y"};
  AvNet *view = av_net(t, "network", ((int[]){1 + hidden, hidden, 1}), 3, inputs, 1 + hidden, outputs_names, 1);
  show_weights(view, &network);
  static const char *const series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "loss");
  av_set(t, "chunk", av_int(chunk));
  Trainer trainer = {&network, view, sequence, states};

  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  const double rate = av_get_real(input, "rate");
  av_plot_add(chart, "loss", 0, loss(&network, xs, targets, count));
  for (int epoch = 1; epoch <= epochs; epoch++) {
    av_set(t, "epoch", av_int(epoch));
    double **history = AV_NEW(double *, count + 1);
    double *outputs = AV_NEW(double, count);
    forward(&trainer, history, outputs);
    backward(&trainer, history, outputs, targets, rate, chunk);
    if (epoch == 1) {
      av_note(t, "Later epochs repeat exactly these steps. From here on only the loss and the weights are shown");
      av_net_clear(view);
      av_pause(t);  // training goes on, but its steps are no longer recorded
    }
    if (epoch % every == 0 || epoch == epochs) {
      av_resume(t);
      av_set(t, "epoch", av_int(epoch));
      show_weights(view, &network);
      av_plot_add(chart, "loss", epoch, loss(&network, xs, targets, count));
      av_pause(t);
    }
  }
  av_resume(t);

  // Run the trained network over the sequence once more and compare its outputs with the targets.
  av_net_clear(view);
  double **history = AV_NEW(double *, count + 1);
  double *outputs = AV_NEW(double, count);
  forward(&trainer, history, outputs);
  for (int k = 0; k < count; k++) {
    const double error = outputs[k] - targets[k];
    av_grid_set_real(sequence, 3, k, error);
    av_grid_mark(sequence, 2, k, fabs(error) < 0.25 ? "done" : "rejected");
  }
}

ALGOVIZ_TOPIC("machine-learning/recurrent-network", run);
