// Residual connections and normalisation: what lets a deep, narrow network train at all.
//
// One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
// h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
// the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
// momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

const double LIMIT = 10000.0;  // a loss above this (or not a number) means training has blown up
const double FITTED = 0.02;    // a loss below this counts as having fitted the curve
const int STARVED = 5;  // a first layer whose bar is this low (percent of the largest) gets next to no error signal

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

// What one forward pass leaves behind: the signal after each layer, and each layer's input and output.
struct Pass {
  Matrix streams;   // streams[k] is the signal entering layer k; the last one feeds the output
  Vector sizes;     // the size each layer divided its input by (1 unless normalising)
  Matrix reads;     // what each layer read
  Matrix branches;  // what each layer computed
  double output = 0.0;
};

// One number in, `depth` layers of `width` units, one number out.
struct DeepNetwork {
  std::size_t depth;
  std::size_t width;
  std::string wiring;
  Vector w_in;
  Vector b_in;
  std::vector<Matrix> weights;
  Matrix biases;
  Vector w_out;
  double b_out = 0.0;
  // One velocity per parameter, for momentum.
  Vector v_w_in;
  Vector v_b_in;
  std::vector<Matrix> v_weights;
  Matrix v_biases;
  Vector v_w_out;
  double v_b_out = 0.0;

  DeepNetwork(std::size_t layers, std::size_t units, std::string kind, Prng& prng, double scale)
      : depth(layers),
        width(units),
        wiring(std::move(kind)),
        b_in(units, 0.0),
        biases(layers, Vector(units, 0.0)),
        v_w_in(units, 0.0),
        v_b_in(units, 0.0),
        v_weights(layers, Matrix(units, Vector(units, 0.0))),
        v_biases(layers, Vector(units, 0.0)),
        v_w_out(units, 0.0) {
    for (std::size_t i = 0; i < width; i++) w_in.push_back(prng.next_gaussian());
    for (std::size_t layer = 0; layer < depth; layer++) {
      Matrix rows;
      for (std::size_t j = 0; j < width; j++) {
        Vector row;
        for (std::size_t i = 0; i < width; i++) {
          const double draw = prng.next_gaussian();
          row.push_back(draw * scale);
        }
        rows.push_back(row);
      }
      weights.push_back(rows);
    }
    for (std::size_t i = 0; i < width; i++) {
      const double draw = prng.next_gaussian();
      w_out.push_back(draw * 0.5);
    }
  }

  // Run one input through the network, keeping what the backward pass will need.
  Pass forward(double x) const {
    Pass run;
    Vector h;
    for (std::size_t i = 0; i < width; i++) h.push_back(w_in[i] * x + b_in[i]);
    run.streams.push_back(h);
    for (std::size_t layer = 0; layer < depth; layer++) {
      double size = 1.0;
      Vector read = h;
      if (wiring == "residual+norm") {
        double total = 0.0;
        for (std::size_t i = 0; i < width; i++) total += h[i] * h[i];
        size = square_root(total / static_cast<double>(width) + 1e-6);
        for (std::size_t i = 0; i < width; i++) read[i] = h[i] / size;
      }
      Vector branch;
      for (std::size_t j = 0; j < width; j++) {
        double total = biases[layer][j];
        for (std::size_t i = 0; i < width; i++) total += weights[layer][j][i] * read[i];
        branch.push_back(total > 0.0 ? total : 0.0);
      }
      run.sizes.push_back(size);
      run.reads.push_back(read);
      run.branches.push_back(branch);
      if (wiring == "plain") {
        h = branch;
      } else {
        for (std::size_t i = 0; i < width; i++) h[i] = h[i] + branch[i];
      }
      run.streams.push_back(h);
    }
    double total = b_out;
    for (std::size_t i = 0; i < width; i++) total += w_out[i] * h[i];
    run.output = total;
    return run;
  }

  double predict(double x) const { return forward(x).output; }
};

// The slope of the loss for every parameter, summed over the examples, and the error signal per layer.
struct Slopes {
  Vector w_in;
  Vector b_in;
  std::vector<Matrix> weights;
  Matrix biases;
  Vector w_out;
  double b_out = 0.0;
  Vector signal;  // the mean size of the error arriving at each layer's units
  double loss = 0.0;

  Slopes(std::size_t depth, std::size_t width)
      : w_in(width, 0.0),
        b_in(width, 0.0),
        weights(depth, Matrix(width, Vector(width, 0.0))),
        biases(depth, Vector(width, 0.0)),
        w_out(width, 0.0),
        signal(depth, 0.0) {}
};

// Backpropagation over all the examples: the mean squared error and its slope for every parameter.
Slopes backward(const DeepNetwork& net, const Vector& xs, const Vector& ys) {
  Slopes slopes(net.depth, net.width);
  const double count = static_cast<double>(xs.size());
  const std::size_t width = net.width;
  const double units = static_cast<double>(width);
  for (std::size_t k = 0; k < xs.size(); k++) {
    const Pass run = net.forward(xs[k]);
    const double error = run.output - ys[k];
    slopes.loss += error * error / count;
    const double d_out = 2.0 * error / count;
    slopes.b_out += d_out;
    const Vector& last = run.streams[net.depth];
    Vector d_stream;  // the slope of the loss for the signal leaving the current layer
    for (std::size_t i = 0; i < width; i++) {
      slopes.w_out[i] += d_out * last[i];
      d_stream.push_back(d_out * net.w_out[i]);
    }
    for (std::size_t layer = net.depth; layer-- > 0;) {
      // Through the ReLU: a unit that is switched off passes nothing back.
      Vector d_branch;
      for (std::size_t j = 0; j < width; j++) d_branch.push_back(run.branches[layer][j] > 0.0 ? d_stream[j] : 0.0);
      Vector d_read(width, 0.0);
      for (std::size_t j = 0; j < width; j++) {
        slopes.signal[layer] += std::fabs(d_branch[j]) / units;
        slopes.biases[layer][j] += d_branch[j];
        for (std::size_t i = 0; i < width; i++) {
          slopes.weights[layer][j][i] += d_branch[j] * run.reads[layer][i];
          d_read[i] += d_branch[j] * net.weights[layer][j][i];
        }
      }
      if (net.wiring == "residual+norm") {
        // Through h / rms(h): the part of the slope along h itself is removed.
        const Vector& h = run.streams[layer];
        const double size = run.sizes[layer];
        double along = 0.0;
        for (std::size_t i = 0; i < width; i++) along += d_read[i] * h[i];
        for (std::size_t i = 0; i < width; i++) {
          d_read[i] = d_read[i] / size - h[i] * along / (units * size * size * size);
        }
      }
      if (net.wiring == "plain") {
        d_stream = d_read;
      } else {
        // The skip connection: the slope passes straight through, and the layer's own share is added.
        for (std::size_t i = 0; i < width; i++) d_stream[i] = d_stream[i] + d_read[i];
      }
    }
    for (std::size_t i = 0; i < width; i++) {
      slopes.w_in[i] += d_stream[i] * xs[k];
      slopes.b_in[i] += d_stream[i];
    }
  }
  return slopes;
}

// One step of gradient descent with momentum on every parameter.
void update(DeepNetwork& net, const Slopes& slopes, double rate, double momentum) {
  const std::size_t width = net.width;
  for (std::size_t i = 0; i < width; i++) {
    net.v_w_in[i] = momentum * net.v_w_in[i] - rate * slopes.w_in[i];
    net.w_in[i] += net.v_w_in[i];
    net.v_b_in[i] = momentum * net.v_b_in[i] - rate * slopes.b_in[i];
    net.b_in[i] += net.v_b_in[i];
    net.v_w_out[i] = momentum * net.v_w_out[i] - rate * slopes.w_out[i];
    net.w_out[i] += net.v_w_out[i];
  }
  net.v_b_out = momentum * net.v_b_out - rate * slopes.b_out;
  net.b_out += net.v_b_out;
  for (std::size_t layer = 0; layer < net.depth; layer++) {
    for (std::size_t j = 0; j < width; j++) {
      net.v_biases[layer][j] = momentum * net.v_biases[layer][j] - rate * slopes.biases[layer][j];
      net.biases[layer][j] += net.v_biases[layer][j];
      for (std::size_t i = 0; i < width; i++) {
        net.v_weights[layer][j][i] = momentum * net.v_weights[layer][j][i] - rate * slopes.weights[layer][j][i];
        net.weights[layer][j][i] += net.v_weights[layer][j][i];
      }
    }
  }
}

// The mean size of the signal leaving the last layer, as a percentage of its size entering the first.
int forward_growth(const DeepNetwork& net, const Vector& xs) {
  double first = 0.0;
  double last = 0.0;
  for (double x : xs) {
    const Pass run = net.forward(x);
    for (std::size_t i = 0; i < net.width; i++) {
      first += std::fabs(run.streams[0][i]);
      last += std::fabs(run.streams[net.depth][i]);
    }
  }
  if (first == 0.0) return 0;
  return static_cast<int>(last / first * 100.0 + 0.5);
}

// Each layer's error signal as a percentage of the largest; only the bars that change are rewritten.
void show_signal(const Vector& signal, TracedArray& bars) {
  double largest = 0.0;
  for (double value : signal) {
    if (value > largest) largest = value;
  }
  for (std::size_t layer = 0; layer < signal.size(); layer++) {
    const int share = largest > 0.0 ? static_cast<int>(signal[layer] / largest * 100.0 + 0.5) : 0;
    const int at = static_cast<int>(layer);
    if (bars.peek(at) != share) bars.set(at, share);
  }
}

double clamp(double value, double low, double high) { return value < low ? low : value > high ? high : value; }

void run(const Json& input, Tracer& t) {
  const int depth = static_cast<int>(input["depth"].as_int());
  const std::string wiring = input["wiring"].as_string();
  const int count = static_cast<int>(input["points"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  DeepNetwork net(static_cast<std::size_t>(depth), static_cast<std::size_t>(input["width"].as_int()), wiring, prng,
                  input["start"].as_double());
  Vector xs;
  Vector ys;
  for (int k = 0; k < count; k++) {
    xs.push_back(-1.0 + 2.0 * k / (count - 1));
    ys.push_back(fmath::sin(fmath::PI * xs.back()));
  }

  t.legend("target", "The network's curve");
  TracedPlane plane = t.plane("fit", input["plane"]);
  const double low = plane.y_min();
  const double high = plane.y_max();
  for (std::size_t k = 0; k < xs.size(); k++) plane.add(xs[k], ys[k]);
  TracedArray bars = t.array("error signal per layer", std::vector<int>(static_cast<std::size_t>(depth), 0));
  bars.pointer("nearest the input", 0);
  bars.pointer("nearest the output", depth - 1);
  const int epochs = static_cast<int>(input["epochs"].as_int());
  TracedPlot chart = t.plot("loss", {"loss", "fitted below this"}, "epoch", "mean squared error");
  chart.add("fitted below this", 0, FITTED);
  chart.add("fitted below this", epochs, FITTED);
  const double rate = input["rate"].as_double();
  const double momentum = input["momentum"].as_double();
  t.set("wiring", wiring);
  t.set("rate", rate);
  const int growth = forward_growth(net, xs);
  t.set("signal after the last layer, % of the first", growth);
  if (growth <= 2 && wiring == "plain") {
    t.note("The signal has all but faded out by the last layer; the error signal fades the same way on its way back");
  } else if (growth >= 300 && wiring == "residual") {
    t.note("Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error "
           "coming back");
  } else if (wiring == "residual+norm") {
    t.note("Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal");
  }

  const int every = static_cast<int>(input["every"].as_int());
  double first_loss = 0.0;
  double last_loss = 0.0;
  int silent = 0;  // layers that no error signal entered at all in the last pass
  for (int epoch = 0; epoch <= epochs; epoch++) {
    const Slopes slopes = backward(net, xs, ys);
    if (!(slopes.loss <= LIMIT)) {
      t.set("epoch", epoch);
      t.note("The loss has passed " + std::to_string(static_cast<int>(LIMIT)) + " at epoch " +
             std::to_string(epoch) + ": the steps are throwing the weights further out each time");
      return;
    }
    if (epoch == 0) first_loss = slopes.loss;
    last_loss = slopes.loss;
    silent = 0;
    for (double value : slopes.signal) {
      if (value == 0.0) silent++;
    }
    if (epoch % every == 0 || epoch == epochs) {
      t.set("epoch", epoch);
      t.set("loss x 1000", static_cast<int>(slopes.loss * 1000.0 + 0.5));
      chart.add("loss", epoch, slopes.loss);
      show_signal(slopes.signal, bars);
      std::vector<std::pair<double, double>> curve;
      for (double x : xs) curve.emplace_back(x, clamp(net.predict(x), low, high));
      plane.path("curve", curve, false, "target");
    }
    if (epoch < epochs) update(net, slopes, rate, momentum);
  }

  if (last_loss > 0.5 * first_loss && bars.peek(0) <= STARVED) {
    t.note("The loss has hardly moved: almost no error signal reaches the early layers, so they never learn");
  } else if (last_loss > 0.5 * first_loss) {
    t.note("The loss has hardly moved in these epochs");
  } else if (last_loss < FITTED && silent > 0 && wiring != "plain") {
    t.note("The curve is fitted. Layers with every unit switched off (the empty bars): " + std::to_string(silent) +
           " of " + std::to_string(depth) + ". The skip connection carries the signal past them");
  } else if (last_loss < FITTED) {
    t.note("The curve is fitted");
  } else {
    t.note("The loss has fallen, but the curve is not fitted yet");
  }
}

ALGOVIZ_TOPIC("machine-learning/residual-connections", run)

}  // namespace
