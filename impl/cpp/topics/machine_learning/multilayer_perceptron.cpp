// A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Example {
  double x, y, target;
};

// Two inputs, one hidden layer of tanh neurons and a single sigmoid output.
class Network {
 public:
  Network(int hidden, Prng& prng) {
    // Start from random weights between -2 and 2: equal weights would stay equal for ever.
    // hidden_weights[j][i] connects input i to hidden neuron j.
    for (int j = 0; j < hidden; j++) {
      const double first = prng.next_double() * 4.0 - 2.0;
      const double second = prng.next_double() * 4.0 - 2.0;
      hidden_weights.push_back({first, second});
      hidden_biases.push_back(prng.next_double() * 4.0 - 2.0);
    }
    for (int j = 0; j < hidden; j++) output_weights.push_back(prng.next_double() * 4.0 - 2.0);
    output_bias = prng.next_double() * 4.0 - 2.0;
  }

  // What each hidden neuron outputs for one input: tanh of its weighted sum.
  std::vector<double> hidden_outputs(double x, double y) const {
    std::vector<double> outputs;
    for (std::size_t j = 0; j < hidden_weights.size(); j++) {
      outputs.push_back(fmath::tanh(hidden_biases[j] + hidden_weights[j][0] * x + hidden_weights[j][1] * y));
    }
    return outputs;
  }

  // The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum.
  double output(const std::vector<double>& hidden) const {
    double total = output_bias;
    for (std::size_t j = 0; j < hidden.size(); j++) total += output_weights[j] * hidden[j];
    return fmath::sigmoid(total);
  }

  double predict(double x, double y) const { return output(hidden_outputs(x, y)); }

  // One step of gradient descent on one example.
  void train(double x, double y, double target, double rate, TracedNet& view) {
    // Forward pass: compute the output, layer by layer.
    view.clear();
    view.activate(0, {x, y});
    const std::vector<double> hidden = hidden_outputs(x, y);
    view.activate(1, hidden);
    const double out = output(hidden);
    view.activate(2, {out});

    // Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
    const double output_error = out - target;
    view.error(2, {output_error});
    // Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
    std::vector<double> hidden_errors;
    for (std::size_t j = 0; j < hidden.size(); j++) {
      hidden_errors.push_back(output_error * output_weights[j] * (1.0 - hidden[j] * hidden[j]));
    }
    view.error(1, hidden_errors);

    // Update: move every weight against its share of the error.
    for (std::size_t j = 0; j < hidden.size(); j++) output_weights[j] -= rate * output_error * hidden[j];
    output_bias -= rate * output_error;
    view.set_weights(2, {output_weights}, {output_bias});
    for (std::size_t j = 0; j < hidden.size(); j++) {
      hidden_weights[j][0] -= rate * hidden_errors[j] * x;
      hidden_weights[j][1] -= rate * hidden_errors[j] * y;
      hidden_biases[j] -= rate * hidden_errors[j];
    }
    view.set_weights(1, hidden_weights, hidden_biases);
  }

  std::vector<std::vector<double>> hidden_weights;
  std::vector<double> hidden_biases;
  std::vector<double> output_weights;
  double output_bias = 0.0;
};

// Mean cross-entropy: small when confident and right, large when confident and wrong.
double loss(const Network& network, const std::vector<Example>& examples) {
  double total = 0.0;
  for (const Example& example : examples) {
    double output = network.predict(example.x, example.y);
    output = std::min(std::max(output, 1e-12), 1.0 - 1e-12);  // keep the logarithm finite when the network is certain
    if (example.target == 1) {
      total -= fmath::log(output);
    } else {
      total -= fmath::log(1.0 - output);
    }
  }
  return total / static_cast<double>(examples.size());
}

// Show where training has got to: the weights, the loss, and the output for every possible input.
void report(const Network& network, const std::vector<Example>& examples, int epoch, Tracer& t, TracedNet& view,
            TracedPlane& surface, TracedPlot& chart) {
  t.set("epoch", epoch);
  view.set_weights(1, network.hidden_weights, network.hidden_biases);
  view.set_weights(2, {network.output_weights}, {network.output_bias});
  surface.set_field(25, 25, [&](double x, double y) { return network.predict(x, y); });
  chart.add("loss", epoch, loss(network, examples));
}

// Train for a number of epochs. Every step of the first is shown, then a report every few epochs.
void train(Network& network, const std::vector<Example>& examples, int epochs, double rate, int every, Tracer& t,
           TracedNet& view, TracedPlane& surface, TracedPlot& chart) {
  report(network, examples, 0, t, view, surface, chart);
  for (int epoch = 1; epoch <= epochs; epoch++) {
    for (const Example& example : examples) network.train(example.x, example.y, example.target, rate, view);
    if (epoch == 1) {
      t.note("Later epochs repeat exactly these steps. From here on only the results are shown");
      view.clear();
      t.pause();  // training goes on, but its steps are no longer recorded
    }
    if (epoch % every == 0 || epoch == epochs) {
      t.resume();
      report(network, examples, epoch, t, view, surface, chart);
      t.pause();
    }
  }
  t.resume();
}

void run(const Json& input, Tracer& t) {
  std::vector<Example> examples;
  for (const Json& example : input["examples"].as_array()) {
    examples.push_back({example[0].as_double(), example[1].as_double(), example[2].as_double()});
  }
  const int hidden = static_cast<int>(input["hidden"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Network network(hidden, prng);
  TracedNet view = t.net("network", {2, hidden, 1}, {"x", "y"}, {"class"});
  TracedPlane surface = t.plane("output", input["plane"]);
  std::vector<int> points;
  for (const Example& example : examples) {
    const int point = surface.add(example.x, example.y);
    surface.group(point, static_cast<int>(example.target));
    points.push_back(point);
  }
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "loss");
  train(network, examples, static_cast<int>(input["epochs"].as_int()), input["rate"].as_double(),
        static_cast<int>(input["every"].as_int()), t, view, surface, chart);

  // Ask the trained network about each example in turn.
  for (std::size_t k = 0; k < examples.size(); k++) {
    const Example& example = examples[k];
    view.clear();
    view.activate(0, {example.x, example.y});
    const std::vector<double> hidden_values = network.hidden_outputs(example.x, example.y);
    view.activate(1, hidden_values);
    const double output = network.output(hidden_values);
    view.activate(2, {output});
    surface.mark(points[k], (output >= 0.5) == (example.target == 1) ? "done" : "rejected");
  }
}

ALGOVIZ_TOPIC("machine-learning/multilayer-perceptron", run);

}  // namespace
