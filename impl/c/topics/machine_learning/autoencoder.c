// Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.
#include "algoviz/topic.h"

// An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs.
typedef struct {
  int size, code;
  double *encoder;  // code x size, row-major: encoder[j * size + i] connects input i to code neuron j
  double *encoder_biases;
  double *decoder;  // size x code, row-major: decoder[k * code + j] connects code neuron j to output k
  double *decoder_biases;
} Autoencoder;

static Autoencoder new_autoencoder(int size, int code, AvPrng *prng) {
  // Small random weights between -1 and 1: equal weights would stay equal for ever.
  Autoencoder network = {size, code, AV_NEW(double, code * size), AV_NEW(double, code), AV_NEW(double, size * code),
                         AV_NEW(double, size)};
  for (int j = 0; j < code; j++) {
    for (int i = 0; i < size; i++) network.encoder[j * size + i] = av_prng_next_double(prng) * 2.0 - 1.0;
    network.encoder_biases[j] = av_prng_next_double(prng) * 2.0 - 1.0;
  }
  for (int k = 0; k < size; k++) {
    for (int j = 0; j < code; j++) network.decoder[k * code + j] = av_prng_next_double(prng) * 2.0 - 1.0;
    network.decoder_biases[k] = av_prng_next_double(prng) * 2.0 - 1.0;
  }
  return network;
}

// The code: each middle neuron outputs the sigmoid of its weighted sum.
static double *encode(const Autoencoder *network, const double *pattern) {
  double *code = AV_NEW(double, network->code);
  for (int j = 0; j < network->code; j++) {
    double total = network->encoder_biases[j];
    for (int i = 0; i < network->size; i++) total += network->encoder[j * network->size + i] * pattern[i];
    code[j] = av_sigmoid(total);
  }
  return code;
}

// The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on.
static double *decode(const Autoencoder *network, const double *code) {
  double *output = AV_NEW(double, network->size);
  for (int k = 0; k < network->size; k++) {
    double total = network->decoder_biases[k];
    for (int j = 0; j < network->code; j++) total += network->decoder[k * network->code + j] * code[j];
    output[k] = av_sigmoid(total);
  }
  return output;
}

// One step of gradient descent on one pattern: the pattern is both the input and the target.
static void train_step(Autoencoder *network, const double *pattern, double rate, AvNet *view) {
  const int size = network->size, n = network->code;
  av_net_clear(view);
  av_net_activate(view, 0, pattern, size);
  const double *code = encode(network, pattern);
  av_net_activate(view, 1, code, n);
  const double *output = decode(network, code);
  av_net_activate(view, 2, output, size);

  // With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
  double *output_errors = AV_NEW(double, size);
  for (int k = 0; k < size; k++) output_errors[k] = output[k] - pattern[k];
  av_net_error(view, 2, output_errors, size);
  // Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
  double *code_errors = AV_NEW(double, n);
  for (int j = 0; j < n; j++) {
    double blame = 0.0;
    for (int k = 0; k < size; k++) blame += output_errors[k] * network->decoder[k * n + j];
    code_errors[j] = blame * code[j] * (1.0 - code[j]);
  }
  av_net_error(view, 1, code_errors, n);

  // Update: move every weight against its share of the error.
  for (int k = 0; k < size; k++) {
    for (int j = 0; j < n; j++) network->decoder[k * n + j] -= rate * output_errors[k] * code[j];
    network->decoder_biases[k] -= rate * output_errors[k];
  }
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < size; i++) network->encoder[j * size + i] -= rate * code_errors[j] * pattern[i];
    network->encoder_biases[j] -= rate * code_errors[j];
  }
  av_net_set_weights(view, 2, network->decoder, size, n, network->decoder_biases);
  av_net_set_weights(view, 1, network->encoder, n, size, network->encoder_biases);
}

// Mean cross-entropy per bit between each pattern and its reconstruction.
static double loss(const Autoencoder *network, double **patterns, int count) {
  double total = 0.0;
  for (int p = 0; p < count; p++) {
    const double *output = decode(network, encode(network, patterns[p]));
    for (int k = 0; k < network->size; k++) {
      const double guess = fmin(fmax(output[k], 1e-12), 1.0 - 1e-12);  // keep the logarithm finite when the network is certain
      if (patterns[p][k] == 1.0) {
        total -= av_log(guess);
      } else {
        total -= av_log(1.0 - guess);
      }
    }
  }
  return total / (double)(count * network->size);
}

// Move each pattern's point to its code: where the two middle neurons put it.
static void show_codes(const Autoencoder *network, double **patterns, int count, AvPlane *codes, const int *points) {
  for (int p = 0; p < count; p++) {
    const double *code = encode(network, patterns[p]);
    av_plane_move(codes, points[p], code[0], code[1]);
  }
}

static const char *bits_of(const double *pattern, int size) {
  char *text = AV_NEW(char, size + 1);
  for (int k = 0; k < size; k++) text[k] = pattern[k] == 1.0 ? '1' : '0';
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Reconstructed");
  av_legend(t, "rejected", "Not reconstructed");
  const AvJson *given = av_get(input, "patterns");
  const int count = av_len(given);
  double **patterns = AV_NEW(double *, count);
  for (int p = 0; p < count; p++) patterns[p] = av_as_reals(av_at(given, p));
  const int size = av_len(av_at(given, 0));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Autoencoder network = new_autoencoder(size, 2, &prng);
  const char **bits = AV_NEW(const char *, size);
  for (int i = 0; i < size; i++) bits[i] = av_format("bit %d", i + 1);
  AvNet *view = av_net(t, "network", ((int[]){size, 2, size}), 3, bits, size, bits, size);
  av_net_set_weights(view, 1, network.encoder, 2, size, network.encoder_biases);
  av_net_set_weights(view, 2, network.decoder, size, 2, network.decoder_biases);

  // The code space: one point per pattern, at the outputs of the two middle neurons.
  AvPlane *codes = av_plane(
      t, "codes",
      av_json_parse("{\"x_min\": 0, \"x_max\": 1, \"y_min\": 0, \"y_max\": 1, \"x_label\": \"code 1\", \"y_label\": \"code 2\"}"));
  int *points = AV_NEW(int, count);
  for (int p = 0; p < count; p++) {
    const double *code = encode(&network, patterns[p]);
    const int point = av_plane_add_labelled(codes, code[0], code[1], bits_of(patterns[p], size), "dot");
    av_plane_group(codes, point, p);
    points[p] = point;
  }
  const char *series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "cross-entropy per bit");
  av_plot_add(chart, "loss", 0, loss(&network, patterns, count));

  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  const double rate = av_get_real(input, "rate");
  for (int epoch = 1; epoch <= epochs; epoch++) {
    for (int p = 0; p < count; p++) train_step(&network, patterns[p], rate, view);
    if (epoch == 1) {
      av_note(t, "Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown");
      av_net_clear(view);
      av_pause(t);  // training goes on, but its steps are no longer recorded
    }
    if (epoch % every == 0 || epoch == epochs) {
      av_resume(t);
      av_set(t, "epoch", av_int(epoch));
      av_net_set_weights(view, 1, network.encoder, 2, size, network.encoder_biases);
      av_net_set_weights(view, 2, network.decoder, size, 2, network.decoder_biases);
      show_codes(&network, patterns, count, codes, points);
      av_plot_add(chart, "loss", epoch, loss(&network, patterns, count));
      av_pause(t);
    }
  }
  av_resume(t);

  // Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
  const char **names = AV_NEW(const char *, count);
  for (int p = 0; p < count; p++) names[p] = bits_of(patterns[p], size);
  AvGrid *reconstruction = av_table(t, "reconstruction", names, count, bits, size);
  for (int p = 0; p < count; p++) {
    av_net_clear(view);
    av_net_activate(view, 0, patterns[p], size);
    const double *code = encode(&network, patterns[p]);
    av_net_activate(view, 1, code, 2);
    const double *output = decode(&network, code);
    av_net_activate(view, 2, output, size);
    bool right = true;
    for (int k = 0; k < size; k++) {
      av_grid_set_real(reconstruction, p, k, output[k]);
      if ((output[k] >= 0.5) != (patterns[p][k] == 1.0)) right = false;
    }
    av_plane_mark(codes, points[p], right ? "done" : "rejected");
  }
}

ALGOVIZ_TOPIC("machine-learning/autoencoder", run);
