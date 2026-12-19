// Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//
// The network is small and fixed: its weights are the input. Random points are run through it, the activations
// of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
// predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
// trained on shuffled labels: whatever it scores there, it scores by memorising.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;
using Labels = std::vector<int>;  // 1 where the point has the property, 0 where it does not

const int READABLE = 90;  // held-out accuracy, in percent, from which a property counts as read by the probe

// Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases, and the
// output layer is the same sum without the ReLU.
struct Network {
  std::vector<Matrix> weights;
  Matrix biases;

  explicit Network(const Json& layers) {
    for (const Json& layer : layers.as_array()) {
      Matrix rows;
      for (const Json& row : layer["weights"].as_array()) {
        Vector values;
        for (const Json& value : row.as_array()) values.push_back(value.as_double());
        rows.push_back(values);
      }
      weights.push_back(rows);
      Vector layer_biases;
      for (const Json& value : layer["biases"].as_array()) layer_biases.push_back(value.as_double());
      biases.push_back(layer_biases);
    }
  }

  // The values of every layer for one input point: the hidden layers in order, then the output.
  Matrix activations(const Vector& point) const {
    Matrix result;
    Vector values = point;
    const std::size_t last = weights.size() - 1;
    for (std::size_t k = 0; k < weights.size(); k++) {
      Vector layer;
      for (std::size_t j = 0; j < weights[k].size(); j++) {
        double total = biases[k][j];
        for (std::size_t i = 0; i < values.size(); i++) total += weights[k][j][i] * values[i];
        layer.push_back(k == last || total > 0.0 ? total : 0.0);
      }
      result.push_back(layer);
      values = layer;
    }
    return result;
  }
};

// The property the probe is asked to predict. Each is a fact about the input point alone.
bool has_property(const std::string& kind, const Vector& point) {
  const double x = point[0];
  const double y = point[1];
  if (kind == "same sign") return x * y > 0.0;
  if (kind == "right half") return x > 0.0;
  if (kind == "checkerboard") {
    // Squares half a unit wide, alternately in and out.
    const int column = static_cast<int>((x + 1.0) * 2.0);
    const int row = static_cast<int>((y + 1.0) * 2.0);
    return (column + row) % 2 == 0;
  }
  return x + y > 0.0;  // "upper right"
}

// log(sigmoid(x)), arranged so that neither tail overflows.
double log_sigmoid(double x) {
  if (x >= 0.0) return -fmath::log(1.0 + fmath::exp(-x));
  return x - fmath::log(1.0 + fmath::exp(x));
}

// Logistic regression: a weight for each unit of the layer, and a bias.
struct Probe {
  Vector weights;
  double bias = 0.0;

  explicit Probe(std::size_t width) : weights(width, 0.0) {}

  double score(const Vector& activation) const {
    double total = bias;
    for (std::size_t i = 0; i < weights.size(); i++) total += weights[i] * activation[i];
    return total;
  }

  bool predicts(const Vector& activation) const { return score(activation) > 0.0; }

  // The mean of -log(probability given to the true label).
  double loss(const Matrix& activations, const Labels& labels) const {
    double total = 0.0;
    for (std::size_t k = 0; k < labels.size(); k++) {
      const double value = score(activations[k]);
      total -= labels[k] == 1 ? log_sigmoid(value) : log_sigmoid(-value);
    }
    return total / static_cast<double>(labels.size());
  }

  // One step of gradient descent on the loss over all the training points.
  void step(const Matrix& activations, const Labels& labels, double rate) {
    Vector slope(weights.size(), 0.0);
    double bias_slope = 0.0;
    for (std::size_t k = 0; k < labels.size(); k++) {
      const double error = fmath::sigmoid(score(activations[k])) - (labels[k] == 1 ? 1.0 : 0.0);
      for (std::size_t i = 0; i < slope.size(); i++) slope[i] += error * activations[k][i];
      bias_slope += error;
    }
    const double count = static_cast<double>(labels.size());
    for (std::size_t i = 0; i < slope.size(); i++) weights[i] -= rate * slope[i] / count;
    bias -= rate * bias_slope / count;
  }

  double accuracy(const Matrix& activations, const Labels& labels) const {
    int right = 0;
    for (std::size_t k = 0; k < labels.size(); k++) {
      if (predicts(activations[k]) == (labels[k] == 1)) right++;
    }
    return static_cast<double>(right) / static_cast<double>(labels.size());
  }
};

// Fit the probe, adding its loss to the chart every `every` epochs.
void train(Probe& probe, const Matrix& activations, const Labels& labels, double rate, int epochs, int every,
           TracedPlot& chart, const std::string& name) {
  chart.add(name, 0, probe.loss(activations, labels));
  for (int epoch = 1; epoch <= epochs; epoch++) {
    probe.step(activations, labels, rate);
    if (epoch % every == 0 || epoch == epochs) chart.add(name, epoch, probe.loss(activations, labels));
  }
}

// A share as a whole percentage, rounded half away from zero.
int percent(double share) {
  const double scaled = share * 100.0;
  return scaled >= 0.0 ? static_cast<int>(scaled + 0.5) : -static_cast<int>(-scaled + 0.5);
}

// Newton's method for the square root: the same steps in every language.
double square_root(double x) {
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
double cosine(const Vector& a, const Vector& b) {
  double dot = 0.0;
  double a_square = 0.0;
  double b_square = 0.0;
  for (std::size_t i = 0; i < a.size(); i++) {
    dot += a[i] * b[i];
    a_square += a[i] * a[i];
    b_square += b[i] * b[i];
  }
  const double length = square_root(a_square) * square_root(b_square);
  return length > 0.0 ? dot / length : 0.0;
}

// Points spread evenly over the square from -1 to 1.
Matrix make_points(Prng& prng, int count) {
  Matrix points;
  for (int n = 0; n < count; n++) {
    const double first = prng.next_double();
    const double second = prng.next_double();
    points.push_back({2.0 * first - 1.0, 2.0 * second - 1.0});
  }
  return points;
}

// The same labels dealt out to the points at random: the control task.
Labels shuffled(const Labels& labels, Prng& prng) {
  Labels copy = labels;
  prng.shuffle(copy);
  return copy;
}

// Mark the held-out points this probe gets wrong, and clear the marks of the probe before.
void show_mistakes(const Probe& probe, const Matrix& activations, const Labels& labels, TracedPlane& plane,
                   const std::vector<int>& dots) {
  std::vector<int> wrong;
  for (std::size_t k = 0; k < dots.size(); k++) {
    if (probe.predicts(activations[k]) != (labels[k] == 1)) wrong.push_back(dots[k]);
  }
  plane.mark_all(dots, "idle");
  if (!wrong.empty()) plane.mark_all(wrong, "target");
}

// One layer's activations for every point.
Matrix layer_of(const std::vector<Matrix>& activations, std::size_t layer) {
  Matrix values;
  for (const Matrix& one : activations) values.push_back(one[layer]);
  return values;
}

void run(const Json& input, Tracer& t) {
  const Network network(input["layers"]);
  const std::string kind = input["property"].as_string();
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Matrix train_points = make_points(prng, static_cast<int>(input["train"].as_int()));
  const Matrix test_points = make_points(prng, static_cast<int>(input["held_out"].as_int()));
  Labels train_labels;
  for (const Vector& p : train_points) train_labels.push_back(has_property(kind, p) ? 1 : 0);
  Labels test_labels;
  for (const Vector& p : test_points) test_labels.push_back(has_property(kind, p) ? 1 : 0);
  const Labels control_train = shuffled(train_labels, prng);
  const Labels control_test = shuffled(test_labels, prng);
  std::vector<Matrix> train_activations;
  for (const Vector& p : train_points) train_activations.push_back(network.activations(p));
  std::vector<Matrix> test_activations;
  for (const Vector& p : test_points) test_activations.push_back(network.activations(p));
  t.legend("target", "Probe wrong");
  t.legend("done", "Read by the probe");

  const std::size_t depth = network.weights.size();
  std::vector<int> sizes = {2};
  for (const Vector& layer_biases : network.biases) sizes.push_back(static_cast<int>(layer_biases.size()));
  std::vector<std::string> outputs;
  for (const Json& name : input["outputs"].as_array()) outputs.push_back(name.as_string());
  TracedNet net = t.net("network", sizes, {"x", "y"}, outputs);
  for (std::size_t k = 0; k < depth; k++) {
    net.set_weights(static_cast<int>(k) + 1, network.weights[k], network.biases[k]);
  }
  net.activate(0, test_points[0]);
  for (std::size_t k = 0; k < depth; k++) net.activate(static_cast<int>(k) + 1, test_activations[0][k]);
  TracedPlane plane = t.plane("held-out points", input["plane"]);
  std::vector<int> dots;
  for (std::size_t k = 0; k < test_points.size(); k++) {
    dots.push_back(
        plane.add(test_points[k][0], test_points[k][1], std::nullopt, test_labels[k] == 1 ? "diamond" : "dot"));
  }
  t.set("property", kind);
  t.note("Diamonds have the property '" + kind + "', dots do not; the probes never train on these points");

  const std::vector<int> probed = input["probed"].as_int_vector();
  std::vector<std::string> names;
  for (int layer : probed) names.push_back("layer " + std::to_string(layer));
  std::vector<std::string> series = names;
  for (const std::string& name : names) series.push_back(name + " shuffled");
  TracedPlot chart = t.plot("probe loss", series, "epoch", "loss on the training points");
  TracedGrid table = t.table("accuracy", names, {"train %", "held-out %", "shuffled train %", "shuffled held-out %"});
  const double rate = input["rate"].as_double();
  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  std::vector<int> held_out;
  std::vector<int> memorised;
  int overlap = 0;
  bool compared = false;  // whether the last probe could be compared with the output weights
  for (std::size_t at = 0; at < probed.size(); at++) {
    const int row = static_cast<int>(at);
    const std::size_t layer = static_cast<std::size_t>(probed[at]) - 1;
    const Matrix inputs = layer_of(train_activations, layer);
    const Matrix tests = layer_of(test_activations, layer);

    Probe probe(inputs[0].size());
    train(probe, inputs, train_labels, rate, epochs, every, chart, names[at]);
    table.set(row, 0, percent(probe.accuracy(inputs, train_labels)));
    const int accuracy = percent(probe.accuracy(tests, test_labels));
    table.set(row, 1, accuracy);
    show_mistakes(probe, tests, test_labels, plane, dots);
    held_out.push_back(accuracy);
    if (accuracy >= READABLE) table.mark(row, 1, "done");

    // The control: the same activations, the same number of each label, but no rule joining them.
    Probe control(inputs[0].size());
    train(control, inputs, control_train, rate, epochs, every, chart, names[at] + " shuffled");
    const int fitted = percent(control.accuracy(inputs, control_train));
    table.set(row, 2, fitted);
    table.set(row, 3, percent(control.accuracy(tests, control_test)));
    memorised.push_back(fitted);

    if (layer + 1 == depth - 1 && network.weights[depth - 1].size() == 1 && accuracy >= READABLE) {
      // The output is a weighted sum of this layer: does it read along the direction the probe found?
      overlap = percent(cosine(probe.weights, network.weights[depth - 1][0]));
      compared = true;
    }
  }

  std::size_t best = 0;
  int worst = held_out[0];
  for (std::size_t row = 0; row < probed.size(); row++) {
    if (held_out[row] > held_out[best]) best = row;
    if (held_out[row] < worst) worst = held_out[row];
  }
  if (memorised[best] >= READABLE) {
    t.note("The same probe fits " + std::to_string(memorised[best]) +
           "% of shuffled labels on its training points: a high training accuracy proves nothing here");
  } else if (held_out[best] < READABLE) {
    t.note("No probe here reads '" + kind + "' (" + std::to_string(held_out[best]) +
           "% held out at best): a probe finds only what is laid out along a line");
  } else if (worst >= READABLE) {
    t.note("'" + kind + "' can be read with a straight cut at every layer probed");
  } else {
    t.note("'" + kind + "' can be read with a straight cut at " + names[best] + " (" +
           std::to_string(held_out[best]) + "%); the other probes fall short");
  }
  if (compared) {
    t.set("probe along output weights %", overlap);
    if (-50 < overlap && overlap < 50) {
      t.note("The output's weights are almost at right angles to the probe's (" + std::to_string(overlap) +
             "%): readable here, but the output does not read along this direction");
    } else {
      t.note("The output's weights run along the probe's direction (" + std::to_string(overlap) +
             "%): the network computes its answer along it");
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/linear-probe", run)

}  // namespace
