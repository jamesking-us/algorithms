// Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//
// A small network is trained on points of the plane. Each round removes the weights smallest in size until a
// given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
// ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
// before any training ("rewound"), once with fresh random values, and trains each from there.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int PARTS = 3;  // weights per hidden neuron: from x, from y, and to the output

struct Point {
  double x, y, target;
};

// The task: which points of the square from -1 to 1 are class 1.
int label(const std::string& rule, double x, double y) {
  if (rule == "band") return -0.4 < x && x < 0.4 ? 1 : 0;
  if (rule == "circle") return x * x + y * y < 0.45 ? 1 : 0;
  return x > -0.2 && y > -0.2 ? 1 : 0;  // "corner"
}

// `count` points drawn evenly over the square, each with its class.
std::vector<Point> make_points(Prng& prng, int count, const std::string& rule) {
  std::vector<Point> points;
  for (int n = 0; n < count; n++) {
    const double x = prng.next_double() * 2.0 - 1.0;
    const double y = prng.next_double() * 2.0 - 1.0;
    points.push_back({x, y, static_cast<double>(label(rule, x, y))});
  }
  return points;
}

// Two inputs, one hidden layer of tanh neurons, one sigmoid output.
//
// Weight k belongs to hidden neuron k / 3: part 0 comes from x, part 1 from y, part 2 goes to the output.
// Biases are never pruned.
struct Network {
  std::vector<std::vector<double>> hidden_weights;
  std::vector<double> hidden_biases;
  std::vector<double> output_weights;
  double output_bias = 0.0;

  int size() const { return PARTS * static_cast<int>(hidden_biases.size()); }

  double weight(int k) const {
    const auto j = static_cast<std::size_t>(k / PARTS);
    return k % PARTS == 2 ? output_weights[j] : hidden_weights[j][static_cast<std::size_t>(k % PARTS)];
  }

  void set_weight(int k, double value) {
    const auto j = static_cast<std::size_t>(k / PARTS);
    if (k % PARTS == 2) {
      output_weights[j] = value;
    } else {
      hidden_weights[j][static_cast<std::size_t>(k % PARTS)] = value;
    }
  }

  std::vector<double> hidden_outputs(double x, double y) const {
    std::vector<double> outputs;
    for (std::size_t j = 0; j < hidden_biases.size(); j++) {
      outputs.push_back(fmath::tanh(hidden_biases[j] + hidden_weights[j][0] * x + hidden_weights[j][1] * y));
    }
    return outputs;
  }

  // The probability the network gives to class 1.
  double predict(double x, double y) const {
    const std::vector<double> hidden = hidden_outputs(x, y);
    double total = output_bias;
    for (std::size_t j = 0; j < hidden.size(); j++) total += output_weights[j] * hidden[j];
    return fmath::sigmoid(total);
  }
};

// Weights drawn evenly from -1 to 1, biases at zero.
Network random_network(int hidden, Prng& prng) {
  Network network;
  for (int j = 0; j < hidden; j++) {
    const double from_x = prng.next_double() * 2.0 - 1.0;
    const double from_y = prng.next_double() * 2.0 - 1.0;
    network.hidden_weights.push_back({from_x, from_y});
  }
  network.hidden_biases.assign(static_cast<std::size_t>(hidden), 0.0);
  for (int j = 0; j < hidden; j++) network.output_weights.push_back(prng.next_double() * 2.0 - 1.0);
  return network;
}

// Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated.
void train(Network& network, const std::vector<bool>& alive, const std::vector<Point>& points, int epochs,
           double rate) {
  const std::size_t hidden = network.hidden_biases.size();
  for (int epoch = 0; epoch < epochs; epoch++) {
    std::vector<double> slopes(static_cast<std::size_t>(network.size()), 0.0);
    std::vector<double> bias_slopes(hidden, 0.0);
    double output_bias_slope = 0.0;
    for (const Point& p : points) {
      const std::vector<double> values = network.hidden_outputs(p.x, p.y);
      double total = network.output_bias;
      for (std::size_t j = 0; j < hidden; j++) total += network.output_weights[j] * values[j];
      const double error = fmath::sigmoid(total) - p.target;
      output_bias_slope += error;
      for (std::size_t j = 0; j < hidden; j++) {
        slopes[PARTS * j + 2] += error * values[j];
        const double back = error * network.output_weights[j] * (1.0 - values[j] * values[j]);
        slopes[PARTS * j] += back * p.x;
        slopes[PARTS * j + 1] += back * p.y;
        bias_slopes[j] += back;
      }
    }
    const double count = static_cast<double>(points.size());
    for (int k = 0; k < network.size(); k++) {
      if (alive[static_cast<std::size_t>(k)]) {
        network.set_weight(k, network.weight(k) - rate * slopes[static_cast<std::size_t>(k)] / count);
      }
    }
    for (std::size_t j = 0; j < hidden; j++) network.hidden_biases[j] -= rate * bias_slopes[j] / count;
    network.output_bias -= rate * output_bias_slope / count;
  }
}

// The percentage of points the network puts in the right class.
int accuracy(const Network& network, const std::vector<Point>& points) {
  int right = 0;
  for (const Point& p : points) {
    if ((network.predict(p.x, p.y) >= 0.5) == (p.target == 1.0)) right++;
  }
  return 100 * right / static_cast<int>(points.size());
}

// Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left.
int prune(Network& network, std::vector<bool>& alive, int keep) {
  std::vector<int> survivors;
  for (int k = 0; k < network.size(); k++) {
    if (alive[static_cast<std::size_t>(k)]) survivors.push_back(k);
  }
  std::sort(survivors.begin(), survivors.end(), [&](int a, int b) {
    const double size_a = std::fabs(network.weight(a));
    const double size_b = std::fabs(network.weight(b));
    return size_a < size_b || (size_a == size_b && a < b);
  });
  int removed = 0;
  for (int i = 0; i < static_cast<int>(survivors.size()) - keep; i++) {
    const int k = survivors[static_cast<std::size_t>(i)];
    alive[static_cast<std::size_t>(k)] = false;
    network.set_weight(k, 0.0);
    removed++;
  }
  return removed;
}

// A copy of the network with the removed weights set to zero.
Network masked(const Network& network, const std::vector<bool>& alive) {
  Network copy = network;
  for (int k = 0; k < copy.size(); k++) {
    if (!alive[static_cast<std::size_t>(k)]) copy.set_weight(k, 0.0);
  }
  return copy;
}

// Draw the weights (a removed one is a faint zero) and the network's output over the plane.
void show(const Network& network, TracedNet& view, TracedPlane& plane) {
  view.set_weights(1, network.hidden_weights, network.hidden_biases);
  view.set_weights(2, {network.output_weights}, {network.output_bias});
  plane.set_field(21, 21, [&](double x, double y) { return network.predict(x, y); }, false, 0.0, 1.0);
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const std::string rule = input["rule"].as_string();
  const std::vector<Point> training = make_points(prng, static_cast<int>(input["train"].as_int()), rule);
  const std::vector<Point> test = make_points(prng, static_cast<int>(input["test"].as_int()), rule);
  const int hidden = static_cast<int>(input["hidden"].as_int());
  const int epochs = static_cast<int>(input["epochs"].as_int());
  const double rate = input["rate"].as_double();
  Network network = random_network(hidden, prng);
  const Network start = network;  // the values every weight had before training, kept for rewinding
  std::vector<bool> alive(static_cast<std::size_t>(network.size()), true);
  const int total = network.size();

  t.legend("done", "Rewound beats a fresh start");
  t.legend("rejected", "No better than the commoner class");
  TracedNet view = t.net("network", {2, hidden, 1}, {"x", "y"}, {"class 1"});
  TracedPlane plane = t.plane("output", input["plane"]);
  for (const Point& p : training) {
    const int dot = plane.add(p.x, p.y);
    plane.group(dot, static_cast<int>(p.target));
  }
  const std::vector<int> rounds = input["rounds"].as_int_vector();
  std::vector<std::string> rows = {"dense"};
  for (int share : rounds) rows.push_back(std::to_string(share) + "% removed");
  TracedGrid table = t.table("rounds", rows, {"weights", "pruned", "retrained", "rewound", "fresh start"});
  TracedPlot chart = t.plot("test accuracy", {"pruned", "retrained", "rewound", "fresh start"}, "% of weights removed",
                            "test accuracy %", {.y_min = 0, .y_max = 100});
  int ones = 0;
  for (const Point& p : test) {
    if (p.target == 1.0) ones++;
  }
  const int test_count = static_cast<int>(test.size());
  const int majority = 100 * std::max(ones, test_count - ones) / test_count;
  chart.reference("always the commoner class", majority);

  train(network, alive, training, epochs, rate);
  const int dense = accuracy(network, test);
  show(network, view, plane);
  table.set(0, 0, total);
  table.set(0, 1, dense);
  chart.reference("dense", dense);
  t.note("The dense network after " + std::to_string(epochs) + " epochs: " + std::to_string(total) + " weights, " +
         std::to_string(dense) + "% right on " + std::to_string(test_count) + " test points");

  int best_gap = 0;
  int best_round = 0;
  int keep = total;
  for (std::size_t r = 0; r < rounds.size(); r++) {
    const int row = static_cast<int>(r) + 1;
    const int share = rounds[r];
    keep = total - (total * share + 50) / 100;
    const int removed = prune(network, alive, keep);
    t.set("weights left", keep);
    show(network, view, plane);
    const int pruned = accuracy(network, test);
    table.set(row, 0, keep);
    table.set(row, 1, pruned);
    chart.add("pruned", share, pruned);
    t.note("Remove the " + std::to_string(removed) + " smallest weights: " + std::to_string(keep) + " of " +
           std::to_string(total) + " are left, and without retraining " + std::to_string(pruned) + "% are right");

    train(network, alive, training, static_cast<int>(input["retrain"].as_int()), rate);
    show(network, view, plane);
    const int retrained = accuracy(network, test);
    table.set(row, 2, retrained);
    chart.add("retrained", share, retrained);

    // The lottery ticket check: the same mask, trained from the start.
    Network ticket = masked(start, alive);
    view.set_weights(1, ticket.hidden_weights, ticket.hidden_biases);
    view.set_weights(2, {ticket.output_weights}, {ticket.output_bias});
    train(ticket, alive, training, epochs, rate);
    show(ticket, view, plane);
    const int rewound = accuracy(ticket, test);
    table.set(row, 3, rewound);
    chart.add("rewound", share, rewound);

    Network fresh = masked(random_network(hidden, prng), alive);
    view.set_weights(1, fresh.hidden_weights, fresh.hidden_biases);
    view.set_weights(2, {fresh.output_weights}, {fresh.output_bias});
    train(fresh, alive, training, epochs, rate);
    show(fresh, view, plane);
    const int restarted = accuracy(fresh, test);
    table.set(row, 4, restarted);
    chart.add("fresh start", share, restarted);
    if (rewound - restarted > best_gap) {
      best_gap = rewound - restarted;
      best_round = row;
    }
    t.note("Retrained, the pruned network gets " + std::to_string(retrained) + "%. The same " + std::to_string(keep) +
           " connections trained from the start: " + std::to_string(rewound) +
           "% with their original starting values, " + std::to_string(restarted) + "% with fresh ones");
    show(network, view, plane);
  }

  if (best_gap >= 5) {
    table.mark(best_round, 3, "done");
    t.note("At " + rows[static_cast<std::size_t>(best_round)] + " the rewound ticket beats a fresh start by " +
           std::to_string(best_gap) + " points: here the starting values matter, not only which connections survive");
  } else {
    t.note("Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was "
           "learnt");
  }
  const int last = static_cast<int>(rounds.size());
  if (table.value(last, 2) <= majority + 2) {
    table.mark(last, 2, "rejected");
    t.note("With " + std::to_string(keep) +
           " weights left even retraining does no better than always answering the commoner class (" +
           std::to_string(majority) + "%): too much was removed");
  }
}

ALGOVIZ_TOPIC("machine-learning/magnitude-pruning", run)

}  // namespace
