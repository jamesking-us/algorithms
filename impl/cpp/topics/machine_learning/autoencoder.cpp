// Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

// An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs.
class Autoencoder {
 public:
  Autoencoder(int size, int code, Prng& prng) {
    // Small random weights between -1 and 1: equal weights would stay equal for ever.
    // encoder[j][i] connects input i to code neuron j; decoder[k][j] connects code neuron j to output k.
    for (int j = 0; j < code; j++) {
      Vector row;
      for (int i = 0; i < size; i++) row.push_back(prng.next_double() * 2.0 - 1.0);
      encoder.push_back(row);
      encoder_biases.push_back(prng.next_double() * 2.0 - 1.0);
    }
    for (int k = 0; k < size; k++) {
      Vector row;
      for (int j = 0; j < code; j++) row.push_back(prng.next_double() * 2.0 - 1.0);
      decoder.push_back(row);
      decoder_biases.push_back(prng.next_double() * 2.0 - 1.0);
    }
  }

  // The code: each middle neuron outputs the sigmoid of its weighted sum.
  Vector encode(const Vector& pattern) const {
    Vector code;
    for (std::size_t j = 0; j < encoder.size(); j++) {
      double total = encoder_biases[j];
      for (std::size_t i = 0; i < pattern.size(); i++) total += encoder[j][i] * pattern[i];
      code.push_back(fmath::sigmoid(total));
    }
    return code;
  }

  // The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on.
  Vector decode(const Vector& code) const {
    Vector output;
    for (std::size_t k = 0; k < decoder.size(); k++) {
      double total = decoder_biases[k];
      for (std::size_t j = 0; j < code.size(); j++) total += decoder[k][j] * code[j];
      output.push_back(fmath::sigmoid(total));
    }
    return output;
  }

  // One step of gradient descent on one pattern: the pattern is both the input and the target.
  void train(const Vector& pattern, double rate, TracedNet& view) {
    view.clear();
    view.activate(0, pattern);
    const Vector code = encode(pattern);
    view.activate(1, code);
    const Vector output = decode(code);
    view.activate(2, output);

    // With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
    Vector output_errors;
    for (std::size_t k = 0; k < pattern.size(); k++) output_errors.push_back(output[k] - pattern[k]);
    view.error(2, output_errors);
    // Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
    Vector code_errors;
    for (std::size_t j = 0; j < code.size(); j++) {
      double blame = 0.0;
      for (std::size_t k = 0; k < output.size(); k++) blame += output_errors[k] * decoder[k][j];
      code_errors.push_back(blame * code[j] * (1.0 - code[j]));
    }
    view.error(1, code_errors);

    // Update: move every weight against its share of the error.
    for (std::size_t k = 0; k < output.size(); k++) {
      for (std::size_t j = 0; j < code.size(); j++) decoder[k][j] -= rate * output_errors[k] * code[j];
      decoder_biases[k] -= rate * output_errors[k];
    }
    for (std::size_t j = 0; j < code.size(); j++) {
      for (std::size_t i = 0; i < pattern.size(); i++) encoder[j][i] -= rate * code_errors[j] * pattern[i];
      encoder_biases[j] -= rate * code_errors[j];
    }
    view.set_weights(2, decoder, decoder_biases);
    view.set_weights(1, encoder, encoder_biases);
  }

  Matrix encoder;
  Vector encoder_biases;
  Matrix decoder;
  Vector decoder_biases;
};

// Mean cross-entropy per bit between each pattern and its reconstruction.
double loss(const Autoencoder& network, const Matrix& patterns) {
  double total = 0.0;
  for (const Vector& pattern : patterns) {
    const Vector output = network.decode(network.encode(pattern));
    for (std::size_t k = 0; k < pattern.size(); k++) {
      const double guess = std::min(std::max(output[k], 1e-12), 1.0 - 1e-12);  // keep the logarithm finite when the network is certain
      if (pattern[k] == 1.0) {
        total -= fmath::log(guess);
      } else {
        total -= fmath::log(1.0 - guess);
      }
    }
  }
  return total / static_cast<double>(patterns.size() * patterns[0].size());
}

// Move each pattern's point to its code: where the two middle neurons put it.
void show_codes(const Autoencoder& network, const Matrix& patterns, TracedPlane& codes, const std::vector<int>& points) {
  for (std::size_t p = 0; p < patterns.size(); p++) {
    const Vector code = network.encode(patterns[p]);
    codes.move(points[p], code[0], code[1]);
  }
}

std::string bits_of(const Vector& pattern) {
  std::string text;
  for (double bit : pattern) text += bit == 1.0 ? '1' : '0';
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Reconstructed");
  t.legend("rejected", "Not reconstructed");
  Matrix patterns;
  for (const Json& pattern : input["patterns"].as_array()) {
    Vector row;
    for (const Json& bit : pattern.as_array()) row.push_back(bit.as_double());
    patterns.push_back(row);
  }
  const int size = static_cast<int>(patterns[0].size());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Autoencoder network(size, 2, prng);
  std::vector<std::string> bits;
  for (int i = 0; i < size; i++) bits.push_back("bit " + std::to_string(i + 1));
  TracedNet view = t.net("network", {size, 2, size}, bits, bits);
  view.set_weights(1, network.encoder, network.encoder_biases);
  view.set_weights(2, network.decoder, network.decoder_biases);

  // The code space: one point per pattern, at the outputs of the two middle neurons.
  TracedPlane codes = t.plane(
      "codes", Json(Json::Object{{"x_min", 0}, {"x_max", 1}, {"y_min", 0}, {"y_max", 1}, {"x_label", "code 1"}, {"y_label", "code 2"}}));
  std::vector<int> points;
  for (std::size_t p = 0; p < patterns.size(); p++) {
    const Vector code = network.encode(patterns[p]);
    const int point = codes.add(code[0], code[1], bits_of(patterns[p]));
    codes.group(point, static_cast<int>(p));
    points.push_back(point);
  }
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "cross-entropy per bit");
  chart.add("loss", 0, loss(network, patterns));

  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double rate = input["rate"].as_double();
  for (int epoch = 1; epoch <= epochs; epoch++) {
    for (const Vector& pattern : patterns) network.train(pattern, rate, view);
    if (epoch == 1) {
      t.note("Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown");
      view.clear();
      t.pause();  // training goes on, but its steps are no longer recorded
    }
    if (epoch % every == 0 || epoch == epochs) {
      t.resume();
      t.set("epoch", epoch);
      view.set_weights(1, network.encoder, network.encoder_biases);
      view.set_weights(2, network.decoder, network.decoder_biases);
      show_codes(network, patterns, codes, points);
      chart.add("loss", epoch, loss(network, patterns));
      t.pause();
    }
  }
  t.resume();

  // Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
  std::vector<std::string> names;
  for (const Vector& pattern : patterns) names.push_back(bits_of(pattern));
  TracedGrid reconstruction = t.table("reconstruction", names, bits);
  for (std::size_t p = 0; p < patterns.size(); p++) {
    view.clear();
    view.activate(0, patterns[p]);
    const Vector code = network.encode(patterns[p]);
    view.activate(1, code);
    const Vector output = network.decode(code);
    view.activate(2, output);
    bool right = true;
    for (int k = 0; k < size; k++) {
      reconstruction.set_real(static_cast<int>(p), k, output[k]);
      if ((output[k] >= 0.5) != (patterns[p][k] == 1.0)) right = false;
    }
    codes.mark(points[p], right ? "done" : "rejected");
  }
}

ALGOVIZ_TOPIC("machine-learning/autoencoder", run)

}  // namespace
