// Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;

// An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
//
// h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
// The same weights are used at every step: the hidden state is what carries the past.
class Network {
 public:
  Network(int hidden, Prng& prng) {
    // Small random weights between -1 and 1: equal weights would stay equal for ever.
    // recurrent_weights[j][i] connects neuron i at the step before to neuron j now.
    for (int j = 0; j < hidden; j++) {
      input_weights.push_back(prng.next_double() * 2.0 - 1.0);
      Vector row;
      for (int i = 0; i < hidden; i++) row.push_back(prng.next_double() * 2.0 - 1.0);
      recurrent_weights.push_back(row);
      hidden_biases.push_back(prng.next_double() * 2.0 - 1.0);
    }
    for (int j = 0; j < hidden; j++) output_weights.push_back(prng.next_double() * 2.0 - 1.0);
    output_bias = prng.next_double() * 2.0 - 1.0;
  }

  int hidden() const { return static_cast<int>(hidden_biases.size()); }

  // The new hidden state from the input and the state one step before.
  Vector step(double x, const Vector& before) const {
    Vector state;
    for (int j = 0; j < hidden(); j++) {
      double total = hidden_biases[j] + input_weights[j] * x;
      for (std::size_t i = 0; i < before.size(); i++) total += recurrent_weights[j][i] * before[i];
      state.push_back(fmath::tanh(total));
    }
    return state;
  }

  double output(const Vector& state) const {
    double total = output_bias;
    for (std::size_t j = 0; j < state.size(); j++) total += output_weights[j] * state[j];
    return total;
  }

  // The weights into the hidden layer as the picture draws them: from x first, then from each earlier state.
  std::vector<Vector> cell_weights() const {
    std::vector<Vector> rows;
    for (int j = 0; j < hidden(); j++) {
      Vector row{input_weights[j]};
      row.insert(row.end(), recurrent_weights[j].begin(), recurrent_weights[j].end());
      rows.push_back(row);
    }
    return rows;
  }

  Vector input_weights;
  std::vector<Vector> recurrent_weights;
  Vector hidden_biases;
  Vector output_weights;
  double output_bias;
};

// Half the mean squared difference between output and target over the sequence.
double loss(const Network& network, const Vector& xs, const Vector& targets) {
  Vector state(static_cast<std::size_t>(network.hidden()), 0.0);
  double total = 0.0;
  for (std::size_t t = 0; t < xs.size(); t++) {
    state = network.step(xs[t], state);
    const double difference = network.output(state) - targets[t];
    total += 0.5 * difference * difference;
  }
  return total / static_cast<double>(xs.size());
}

// Runs the network over the sequence and back again, showing each step on the picture and the tables.
class Trainer {
 public:
  Trainer(Network& network, TracedNet& view, TracedGrid& sequence, TracedGrid& states)
      : network_(network), view_(view), sequence_(sequence), states_(states) {}

  // Unroll the network over the sequence. Returns the hidden states, h(0) first, and the outputs.
  std::pair<std::vector<Vector>, Vector> forward() {
    const int hidden = network_.hidden();
    std::vector<Vector> history{Vector(static_cast<std::size_t>(hidden), 0.0)};
    Vector outputs;
    for (int t = 0; t < sequence_.cols(); t++) {
      const double x = sequence_.get_real(0, t);
      Vector inputs{x};
      inputs.insert(inputs.end(), history[t].begin(), history[t].end());
      view_.activate(0, inputs);
      const Vector state = network_.step(x, history[t]);
      view_.activate(1, state);
      for (int j = 0; j < hidden; j++) states_.set_real(j, t + 1, state[j]);
      const double y = network_.output(state);
      view_.activate(2, {y});
      sequence_.set_real(2, t, y);
      history.push_back(state);
      outputs.push_back(y);
    }
    return {history, outputs};
  }

  // Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.
  //
  // The blame stops at the start of every chunk of `chunk` steps (truncated backpropagation),
  // so no weight is ever changed to help an output more than `chunk` - 1 steps later.
  void backward(const std::vector<Vector>& history, const Vector& outputs, const Vector& targets, double rate, int chunk) {
    Network& network = network_;
    const int hidden = network.hidden();
    const std::size_t h = static_cast<std::size_t>(hidden);
    const int steps = sequence_.cols();
    Vector input_slope(h, 0.0);
    std::vector<Vector> recurrent_slope(h, Vector(h, 0.0));
    Vector bias_slope(h, 0.0);
    Vector output_slope(h, 0.0);
    double output_bias_slope = 0.0;
    Vector carried(h, 0.0);  // the blame passed back to h(t) from step t + 1
    for (int t = steps - 1; t >= 0; t--) {
      const double error = outputs[t] - targets[t];
      sequence_.set_real(3, t, error);
      view_.error(2, {error});
      const Vector& state = history[t + 1];
      const Vector& before = history[t];
      // Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
      Vector blame;
      for (std::size_t j = 0; j < h; j++) {
        blame.push_back((network.output_weights[j] * error + carried[j]) * (1.0 - state[j] * state[j]));
      }
      view_.error(1, blame);
      for (std::size_t j = 0; j < h; j++) {
        output_slope[j] += error * state[j];
        input_slope[j] += blame[j] * sequence_.real_value(0, t);
        for (std::size_t i = 0; i < h; i++) recurrent_slope[j][i] += blame[j] * before[i];
        bias_slope[j] += blame[j];
      }
      output_bias_slope += error;
      // Pass the blame back to the state one step earlier, unless this step starts a chunk.
      if (t % chunk == 0) {
        carried = Vector(h, 0.0);
      } else {
        carried.clear();
        for (std::size_t i = 0; i < h; i++) {
          double total = 0.0;
          for (std::size_t j = 0; j < h; j++) total += network.recurrent_weights[j][i] * blame[j];
          carried.push_back(total);
        }
      }
      double x_blame = 0.0;
      for (std::size_t j = 0; j < h; j++) x_blame += network.input_weights[j] * blame[j];
      Vector back{x_blame};
      back.insert(back.end(), carried.begin(), carried.end());
      view_.error(0, back);
    }

    // Update: every weight moves against the average of its slopes over the sequence.
    const double scale = rate / steps;
    for (std::size_t j = 0; j < h; j++) {
      network.output_weights[j] -= scale * output_slope[j];
      network.input_weights[j] -= scale * input_slope[j];
      for (std::size_t i = 0; i < h; i++) network.recurrent_weights[j][i] -= scale * recurrent_slope[j][i];
      network.hidden_biases[j] -= scale * bias_slope[j];
    }
    network.output_bias -= scale * output_bias_slope;
    view_.set_weights(1, network.cell_weights(), network.hidden_biases);
    view_.set_weights(2, {network.output_weights}, {network.output_bias});
  }

 private:
  Network& network_;
  TracedNet& view_;
  TracedGrid& sequence_;  // rows: input, target, output, error; one column per step
  TracedGrid& states_;    // one row per hidden neuron; column 0 is the starting state
};

void run(const Json& input, Tracer& t) {
  // The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
  TracedGrid sequence = t.grid("sequence", input["sequence"]);
  Vector xs;
  Vector targets;
  for (int k = 0; k < sequence.cols(); k++) xs.push_back(sequence.real_value(0, k));
  for (int k = 0; k < sequence.cols(); k++) targets.push_back(sequence.real_value(1, k));
  const int hidden = static_cast<int>(input["hidden"].as_int());
  const int chunk = static_cast<int>(input["chunk"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Network network(hidden, prng);

  std::vector<std::string> neurons;
  for (int j = 0; j < hidden; j++) neurons.push_back("h" + std::to_string(j + 1));
  std::vector<std::string> steps;
  for (std::size_t k = 0; k <= xs.size(); k++) steps.push_back(std::to_string(k));
  TracedGrid states = t.table("hidden state", neurons, steps);
  for (int j = 0; j < hidden; j++) states.set_real(j, 0, 0.0);
  std::vector<std::string> inputs{"x"};
  for (int j = 0; j < hidden; j++) inputs.push_back("h" + std::to_string(j + 1) + " before");
  TracedNet view = t.net("network", {1 + hidden, hidden, 1}, inputs, {"y"});
  view.set_weights(1, network.cell_weights(), network.hidden_biases);
  view.set_weights(2, {network.output_weights}, {network.output_bias});
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "loss");
  t.set("chunk", chunk);
  Trainer trainer(network, view, sequence, states);

  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double rate = input["rate"].as_double();
  chart.add("loss", 0, loss(network, xs, targets));
  for (int epoch = 1; epoch <= epochs; epoch++) {
    t.set("epoch", epoch);
    const auto [history, outputs] = trainer.forward();
    trainer.backward(history, outputs, targets, rate, chunk);
    if (epoch == 1) {
      t.note("Later epochs repeat exactly these steps. From here on only the loss and the weights are shown");
      view.clear();
      t.pause();  // training goes on, but its steps are no longer recorded
    }
    if (epoch % every == 0 || epoch == epochs) {
      t.resume();
      t.set("epoch", epoch);
      view.set_weights(1, network.cell_weights(), network.hidden_biases);
      view.set_weights(2, {network.output_weights}, {network.output_bias});
      chart.add("loss", epoch, loss(network, xs, targets));
      t.pause();
    }
  }
  t.resume();

  // Run the trained network over the sequence once more and compare its outputs with the targets.
  view.clear();
  const Vector outputs = trainer.forward().second;
  for (std::size_t k = 0; k < xs.size(); k++) {
    const int column = static_cast<int>(k);
    const double error = outputs[k] - targets[k];
    sequence.set_real(3, column, error);
    sequence.mark(2, column, std::fabs(error) < 0.25 ? "done" : "rejected");
  }
}

ALGOVIZ_TOPIC("machine-learning/recurrent-network", run)

}  // namespace
