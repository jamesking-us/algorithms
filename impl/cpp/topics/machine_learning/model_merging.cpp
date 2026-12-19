// Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//
// A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
// is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
// what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
// by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
// vectors, and the plain average of two separately trained networks is tried instead.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Rules = std::vector<std::string>;

struct Point {
  double x, y;
};

// The tasks: which points of the square from -1 to 1 are class 1.
int label(const std::string& rule, double x, double y) {
  if (rule == "band") return -0.4 < x && x < 0.4 ? 1 : 0;
  if (rule == "stripe") return -0.4 < y && y < 0.4 ? 1 : 0;
  if (rule == "circle") return x * x + y * y < 0.45 ? 1 : 0;
  if (rule == "cross") return x * y > 0.0 ? 1 : 0;
  return x > -0.2 && y > -0.2 ? 1 : 0;  // "corner"
}

std::vector<Point> make_points(Prng& prng, int count) {
  std::vector<Point> points;
  for (int n = 0; n < count; n++) {
    const double x = prng.next_double() * 2.0 - 1.0;
    const double y = prng.next_double() * 2.0 - 1.0;
    points.push_back({x, y});
  }
  return points;
}

// Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list, in order:
// the hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's weights, and
// the two head biases. Merging is arithmetic on such lists.
struct Model {
  int hidden;
  std::vector<double> weights;

  // Where the weight from hidden neuron j to a head is kept.
  std::size_t head_weight(int head, int j) const { return static_cast<std::size_t>(3 * hidden + head * hidden + j); }
  std::size_t head_bias(int head) const { return static_cast<std::size_t>(5 * hidden + head); }

  std::vector<double> hidden_outputs(double x, double y) const {
    std::vector<double> values;
    for (int j = 0; j < hidden; j++) {
      const auto k = static_cast<std::size_t>(j);
      values.push_back(fmath::tanh(weights[2 * static_cast<std::size_t>(hidden) + k] + weights[2 * k] * x +
                                   weights[2 * k + 1] * y));
    }
    return values;
  }

  // The probability a head gives to class 1.
  double output(int head, double x, double y) const {
    const std::vector<double> values = hidden_outputs(x, y);
    double total = weights[head_bias(head)];
    for (int j = 0; j < hidden; j++) total += weights[head_weight(head, j)] * values[static_cast<std::size_t>(j)];
    return fmath::sigmoid(total);
  }
};

// Weights drawn evenly from -scale to scale, biases at zero.
Model random_model(int hidden, double scale, Prng& prng) {
  Model model{hidden, std::vector<double>(static_cast<std::size_t>(5 * hidden + 2), 0.0)};
  for (int k = 0; k < 2 * hidden; k++) model.weights[static_cast<std::size_t>(k)] = (prng.next_double() * 2.0 - 1.0) * scale;
  for (int k = 3 * hidden; k < 5 * hidden; k++) {
    model.weights[static_cast<std::size_t>(k)] = (prng.next_double() * 2.0 - 1.0) * scale;
  }
  return model;
}

// A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not listed is
// not trained, but it still sees the hidden layer change under it.
Model trained(const Model& model, const std::vector<Point>& points, const Rules& rules, const std::vector<int>& heads,
              int epochs, double rate) {
  Model copy = model;
  const int h = copy.hidden;
  std::vector<double>& w = copy.weights;
  for (int epoch = 0; epoch < epochs; epoch++) {
    std::vector<double> slopes(w.size(), 0.0);
    for (const Point& p : points) {
      const std::vector<double> values = copy.hidden_outputs(p.x, p.y);
      std::vector<double> back(static_cast<std::size_t>(h), 0.0);
      for (int head : heads) {
        double total = w[copy.head_bias(head)];
        for (int j = 0; j < h; j++) total += w[copy.head_weight(head, j)] * values[static_cast<std::size_t>(j)];
        const double error = fmath::sigmoid(total) - label(rules[static_cast<std::size_t>(head)], p.x, p.y);
        slopes[copy.head_bias(head)] += error;
        for (int j = 0; j < h; j++) {
          slopes[copy.head_weight(head, j)] += error * values[static_cast<std::size_t>(j)];
          back[static_cast<std::size_t>(j)] += error * w[copy.head_weight(head, j)];
        }
      }
      for (int j = 0; j < h; j++) {
        const auto k = static_cast<std::size_t>(j);
        const double signal = back[k] * (1.0 - values[k] * values[k]);
        slopes[2 * k] += signal * p.x;
        slopes[2 * k + 1] += signal * p.y;
        slopes[2 * static_cast<std::size_t>(h) + k] += signal;
      }
    }
    for (std::size_t k = 0; k < w.size(); k++) w[k] -= rate * slopes[k] / static_cast<double>(points.size());
  }
  return copy;
}

int accuracy(const Model& model, int head, const std::string& rule, const std::vector<Point>& points) {
  int right = 0;
  for (const Point& p : points) {
    if ((model.output(head, p.x, p.y) >= 0.5) == (label(rule, p.x, p.y) == 1)) right++;
  }
  return 100 * right / static_cast<int>(points.size());
}

// base + scale · ((a - base) + (b - base)): both task vectors added to the base.
Model combined(const Model& base, const Model& a, const Model& b, double scale) {
  Model model{base.hidden, {}};
  for (std::size_t k = 0; k < base.weights.size(); k++) {
    model.weights.push_back(base.weights[k] +
                            scale * ((a.weights[k] - base.weights[k]) + (b.weights[k] - base.weights[k])));
  }
  return model;
}

Model averaged(const Model& a, const Model& b) {
  Model model{a.hidden, {}};
  for (std::size_t k = 0; k < a.weights.size(); k++) model.weights.push_back((a.weights[k] + b.weights[k]) / 2.0);
  return model;
}

// Newton's method for the square root: the same steps in every language.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int i = 0; i < 80; i++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// A non-negative number as text with two decimals, the same in every language.
std::string two_places(double x) {
  const int hundredths = static_cast<int>(x * 100.0 + 0.5);
  return std::to_string(hundredths / 100) + "." + std::to_string(hundredths / 10 % 10) +
         std::to_string(hundredths % 10);
}

// The cosine of the angle between the two task vectors: 0 when they change unrelated weights.
double cosine(const Model& base, const Model& a, const Model& b) {
  double dot = 0.0;
  double length_a = 0.0;
  double length_b = 0.0;
  for (std::size_t k = 0; k < base.weights.size(); k++) {
    const double da = a.weights[k] - base.weights[k];
    const double db = b.weights[k] - base.weights[k];
    dot += da * db;
    length_a += da * da;
    length_b += db * db;
  }
  if (length_a == 0.0 || length_b == 0.0) return 0.0;
  return dot / (square_root(length_a) * square_root(length_b));
}

// The table of models and the two planes, each showing one head's output over the square.
struct Board {
  Rules tasks;
  std::vector<Point> test;
  TracedGrid table;
  std::vector<TracedPlane> planes;

  Board(Tracer& t, const std::vector<std::string>& rows, const Rules& task_rules, const std::vector<Point>& training,
        const std::vector<Point>& test_points, const Json& spec)
      : tasks(task_rules),
        test(test_points),
        table(t.table("models", rows, {"task A (" + task_rules[0] + ") %", "task B (" + task_rules[1] + ") %"})) {
    for (int head = 0; head < 2; head++) {
      const std::string name = std::string("task ") + (head == 0 ? "A" : "B") + ": " + tasks[static_cast<std::size_t>(head)];
      planes.push_back(t.plane(name, spec));
      TracedPlane& plane = planes.back();
      for (const Point& p : training) {
        const int dot = plane.add(p.x, p.y);
        plane.group(dot, label(tasks[static_cast<std::size_t>(head)], p.x, p.y));
      }
    }
  }

  // Draw both heads' outputs and fill the model's row with its test accuracy on each task.
  std::vector<int> show(const Model& model, int row) {
    std::vector<int> scores;
    for (int head = 0; head < 2; head++) {
      planes[static_cast<std::size_t>(head)].set_field(
          21, 21, [&](double x, double y) { return model.output(head, x, y); }, false, 0.0, 1.0);
      const int score = accuracy(model, head, tasks[static_cast<std::size_t>(head)], test);
      table.set(row, head, score);
      scores.push_back(score);
    }
    return scores;
  }
};

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const std::vector<Point> training = make_points(prng, static_cast<int>(input["train"].as_int()));
  const std::vector<Point> test = make_points(prng, static_cast<int>(input["test"].as_int()));
  const int hidden = static_cast<int>(input["hidden"].as_int());
  const double scale = input["scale"].as_double();
  const double rate = input["rate"].as_double();
  const Rules general = {input["pretrain"][0].as_string(), input["pretrain"][1].as_string()};
  const Rules tasks = {input["tasks"][0].as_string(), input["tasks"][1].as_string()};
  const bool shared = input["shared_base"].as_bool();
  const int pretrain_epochs = static_cast<int>(input["pretrain_epochs"].as_int());
  const int tune_epochs = static_cast<int>(input["tune_epochs"].as_int());
  t.legend("done", "Merged model");
  t.legend("rejected", "Merge failed");

  if (!shared) {
    Board board(t, {"start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"}, tasks, training,
                test, input["plane"]);
    const Model first = trained(random_model(hidden, scale, prng), training, general, {0, 1}, pretrain_epochs, rate);
    board.show(first, 0);
    const Model second = trained(random_model(hidden, scale, prng), training, general, {0, 1}, pretrain_epochs, rate);
    board.show(second, 1);
    t.note("Two networks trained on the same general task (" + general[0] + " and " + general[1] +
           ") from different random starts");
    const Model tuned_a = trained(first, training, tasks, {0}, tune_epochs, rate);
    const int best_a = board.show(tuned_a, 2)[0];
    const Model tuned_b = trained(second, training, tasks, {1}, tune_epochs, rate);
    const int best_b = board.show(tuned_b, 3)[1];
    const std::vector<int> merged = board.show(averaged(tuned_a, tuned_b), 4);
    if (merged[0] < best_a - 10) board.table.mark(4, 0, "rejected");
    if (merged[1] < best_b - 10) board.table.mark(4, 1, "rejected");
    t.note("Averaging their weights gives " + std::to_string(merged[0]) + "% on task A and " + std::to_string(merged[1]) +
           "% on task B, against " + std::to_string(best_a) + "% and " + std::to_string(best_b) +
           "% for the two tuned networks: hidden neuron 3 of one network has nothing to do with neuron 3 of the "
           "other, so their average is neither");
    return;
  }

  Board board(t, {"base", "tuned on A", "tuned on B", "average", "task arithmetic"}, tasks, training, test,
              input["plane"]);
  const Model base = trained(random_model(hidden, scale, prng), training, general, {0, 1}, pretrain_epochs, rate);
  board.show(base, 0);
  t.note("The base: both heads trained on a general task (" + general[0] + " and " + general[1] + ") for " +
         std::to_string(pretrain_epochs) + " epochs");
  const Model tuned_a = trained(base, training, tasks, {0}, tune_epochs, rate);
  const int best_a = board.show(tuned_a, 1)[0];
  t.note("A copy fine-tuned on task A only (" + tasks[0] + "): " + std::to_string(best_a) + "% on it");
  const Model tuned_b = trained(base, training, tasks, {1}, tune_epochs, rate);
  const int best_b = board.show(tuned_b, 2)[1];
  t.note("Another copy fine-tuned on task B only (" + tasks[1] + "): " + std::to_string(best_b) + "% on it");
  t.set("cosine of task vectors", cosine(base, tuned_a, tuned_b));

  TracedPlot chart = t.plot("scaled task vectors", {"task A", "task B"}, "scale", "test accuracy %",
                            {.y_min = 0, .y_max = 100});
  chart.reference("tuned on A", best_a);
  chart.reference("tuned on B", best_b);
  // The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
  double chosen = 0.0;
  int chosen_fit = -1;
  for (const Json& value : input["scales"].as_array()) {
    const double scaling = value.as_double();
    const Model model = combined(base, tuned_a, tuned_b, scaling);
    chart.add("task A", scaling, accuracy(model, 0, tasks[0], test));
    chart.add("task B", scaling, accuracy(model, 1, tasks[1], test));
    const int fit = accuracy(model, 0, tasks[0], training) + accuracy(model, 1, tasks[1], training);
    if (fit > chosen_fit) {
      chosen_fit = fit;
      chosen = scaling;
    }
  }
  const std::vector<int> average = board.show(combined(base, tuned_a, tuned_b, 0.5), 3);
  t.note("The average of the two copies is the base plus half of each task vector: " + std::to_string(average[0]) +
         "% and " + std::to_string(average[1]) + "%");
  t.set("chosen scale", chosen);
  const std::vector<int> merged = board.show(combined(base, tuned_a, tuned_b, chosen), 4);
  const int worst = std::min(merged[0] - best_a, merged[1] - best_b);
  for (int head = 0; head < 2; head++) board.table.mark(4, head, worst >= -5 ? "done" : "rejected");
  if (worst >= -5) {
    t.note("Base + " + two_places(chosen) + " x (both task vectors), the scale picked on the training points: " +
           std::to_string(merged[0]) + "% and " + std::to_string(merged[1]) +
           "%, within 5 points of each fine-tuned copy on its own task, in one set of weights");
  } else {
    t.note("Base + " + two_places(chosen) + " x (both task vectors): " + std::to_string(merged[0]) + "% and " +
           std::to_string(merged[1]) + "%. Both tasks pull on the same hidden neurons, and the merge costs up to " +
           std::to_string(-worst) + " points against the fine-tuned copies");
  }
}

ALGOVIZ_TOPIC("machine-learning/model-merging", run)

}  // namespace
