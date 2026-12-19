// Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//
// A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
// Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
// the same small amount, up or down according to the sign of the slope of the loss with respect to that
// coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
// tried for comparison.
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

struct Data {
  Matrix points;
  std::vector<int> labels;
};

// The training points and their classes (0 or 1).
//
// "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at -shift,
// with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1 inside a circle.
Data make_data(Prng& prng, const Json& spec, int dim) {
  Data data;
  const int count = static_cast<int>(spec["count"].as_int());
  for (int k = 0; k < count; k++) {
    if (spec["kind"].as_string() == "ring") {
      const double radius = spec["radius"].as_double();
      const double first = prng.next_double();
      const double second = prng.next_double();
      const double x = 2.0 * first - 1.0;
      const double y = 2.0 * second - 1.0;
      data.points.push_back({x, y});
      data.labels.push_back(x * x + y * y < radius * radius ? 1 : 0);
    } else {
      const int label = k % 2;
      const double centre = label == 1 ? spec["shift"].as_double() : -spec["shift"].as_double();
      Vector point;
      for (int i = 0; i < dim; i++) {
        const double bump = prng.next_gaussian();
        point.push_back(centre + spec["spread"].as_double() * bump);
      }
      data.points.push_back(point);
      data.labels.push_back(label);
    }
  }
  return data;
}

// log(sigmoid(x)), arranged so that neither tail overflows.
double log_sigmoid(double x) {
  if (x >= 0.0) return -fmath::log(1.0 + fmath::exp(-x));
  return x - fmath::log(1.0 + fmath::exp(x));
}

// What the attack needs from a classifier: a score (above 0 means class 1), the slope of the loss with
// respect to the input, and a way to train it.
struct Model {
  virtual ~Model() = default;
  virtual double score(const Vector& x) const = 0;
  virtual Vector input_slope(const Vector& x, int label) const = 0;
  virtual void step(const Matrix& points, const std::vector<int>& labels, double rate) = 0;
};

// Logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score).
struct Logistic : Model {
  Vector weights;
  double bias = 0.0;

  explicit Logistic(int dim) : weights(static_cast<std::size_t>(dim), 0.0) {}

  double score(const Vector& x) const override {
    double total = bias;
    for (std::size_t i = 0; i < x.size(); i++) total += weights[i] * x[i];
    return total;
  }

  // The slope of the loss with respect to each coordinate of the input: (p - label)·w.
  Vector input_slope(const Vector& x, int label) const override {
    const double error = fmath::sigmoid(score(x)) - label;
    Vector slope;
    for (double w : weights) slope.push_back(error * w);
    return slope;
  }

  // One step of gradient descent on the mean loss over all the points.
  void step(const Matrix& points, const std::vector<int>& labels, double rate) override {
    Vector slope(weights.size(), 0.0);
    double bias_slope = 0.0;
    for (std::size_t k = 0; k < points.size(); k++) {
      const double error = fmath::sigmoid(score(points[k])) - labels[k];
      for (std::size_t i = 0; i < slope.size(); i++) slope[i] += error * points[k][i];
      bias_slope += error;
    }
    const double count = static_cast<double>(points.size());
    for (std::size_t i = 0; i < slope.size(); i++) weights[i] -= rate * slope[i] / count;
    bias -= rate * bias_slope / count;
  }
};

// One hidden layer of tanh units: score = v·tanh(W·x + c) + b.
struct Network : Model {
  Matrix w;
  Vector c;
  Vector v;
  double bias = 0.0;

  Network(int dim, int hidden, Prng& prng) : c(static_cast<std::size_t>(hidden), 0.0) {
    for (int j = 0; j < hidden; j++) {
      Vector row;
      for (int i = 0; i < dim; i++) row.push_back(prng.next_gaussian());
      w.push_back(row);
    }
    for (int j = 0; j < hidden; j++) {
      const double draw = prng.next_gaussian();
      v.push_back(draw * 0.5);
    }
  }

  Vector hidden(const Vector& x) const {
    Vector values;
    for (std::size_t j = 0; j < c.size(); j++) {
      double total = c[j];
      for (std::size_t i = 0; i < x.size(); i++) total += w[j][i] * x[i];
      values.push_back(fmath::tanh(total));
    }
    return values;
  }

  double score(const Vector& x) const override {
    const Vector h = hidden(x);
    double total = bias;
    for (std::size_t j = 0; j < h.size(); j++) total += v[j] * h[j];
    return total;
  }

  // Backpropagation carried one step further than training needs: down to the input itself.
  Vector input_slope(const Vector& x, int label) const override {
    const Vector h = hidden(x);
    double total = bias;
    for (std::size_t j = 0; j < h.size(); j++) total += v[j] * h[j];
    const double error = fmath::sigmoid(total) - label;
    Vector slope(x.size(), 0.0);
    for (std::size_t j = 0; j < h.size(); j++) {
      const double back = error * v[j] * (1.0 - h[j] * h[j]);
      for (std::size_t i = 0; i < x.size(); i++) slope[i] += back * w[j][i];
    }
    return slope;
  }

  // One step of gradient descent on the mean loss over all the points.
  void step(const Matrix& points, const std::vector<int>& labels, double rate) override {
    const std::size_t units = c.size();
    const std::size_t dim = points[0].size();
    Matrix w_slope(units, Vector(dim, 0.0));
    Vector c_slope(units, 0.0);
    Vector v_slope(units, 0.0);
    double bias_slope = 0.0;
    for (std::size_t k = 0; k < points.size(); k++) {
      const Vector h = hidden(points[k]);
      double total = bias;
      for (std::size_t j = 0; j < units; j++) total += v[j] * h[j];
      const double error = fmath::sigmoid(total) - labels[k];
      bias_slope += error;
      for (std::size_t j = 0; j < units; j++) {
        v_slope[j] += error * h[j];
        const double back = error * v[j] * (1.0 - h[j] * h[j]);
        c_slope[j] += back;
        for (std::size_t i = 0; i < dim; i++) w_slope[j][i] += back * points[k][i];
      }
    }
    const double count = static_cast<double>(points.size());
    for (std::size_t j = 0; j < units; j++) {
      v[j] -= rate * v_slope[j] / count;
      c[j] -= rate * c_slope[j] / count;
      for (std::size_t i = 0; i < dim; i++) w[j][i] -= rate * w_slope[j][i] / count;
    }
    bias -= rate * bias_slope / count;
  }
};

// The mean of -log(probability given to the true class).
double mean_loss(const Model& model, const Data& data) {
  double total = 0.0;
  for (std::size_t k = 0; k < data.points.size(); k++) {
    const double score = model.score(data.points[k]);
    total -= data.labels[k] == 1 ? log_sigmoid(score) : log_sigmoid(-score);
  }
  return total / static_cast<double>(data.points.size());
}

int predicts(const Model& model, const Vector& x) { return model.score(x) > 0.0 ? 1 : 0; }

// The probability the model gives to the point's true class, as a whole percentage.
int true_class_percent(const Model& model, const Vector& x, int label) {
  const double score = model.score(x);
  return static_cast<int>(fmath::sigmoid(label == 1 ? score : -score) * 100.0 + 0.5);
}

// A correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.
//
// Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1 if the
// model gets every point wrong.
int pick_point(const Model& model, const Data& data, const std::string& rule) {
  std::vector<std::size_t> ranked;
  for (std::size_t k = 0; k < data.points.size(); k++) {
    if (predicts(model, data.points[k]) == data.labels[k]) ranked.push_back(k);
  }
  for (std::size_t a = 1; a < ranked.size(); a++) {
    std::size_t b = a;
    while (b > 0 &&
           std::fabs(model.score(data.points[ranked[b]])) < std::fabs(model.score(data.points[ranked[b - 1]]))) {
      std::swap(ranked[b], ranked[b - 1]);
      b--;
    }
  }
  if (ranked.empty()) return -1;
  if (rule == "nearest") return static_cast<int>(ranked.front());
  if (rule == "surest") return static_cast<int>(ranked.back());
  return static_cast<int>(ranked[ranked.size() / 2]);
}

double sign(double x) { return x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0; }

// The point with every coordinate changed by `size` in its given direction (+1, -1 or 0).
Vector moved(const Vector& x, const Vector& directions, double size) {
  Vector there;
  for (std::size_t i = 0; i < x.size(); i++) there.push_back(x[i] + size * directions[i]);
  return there;
}

// Up or down for each coordinate, by coin flip.
Vector random_signs(Prng& prng, int dim) {
  Vector signs;
  for (int i = 0; i < dim; i++) signs.push_back(prng.next_int(2) == 1 ? 1.0 : -1.0);
  return signs;
}

// Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture.
std::vector<std::pair<double, double>> boundary_line(const Logistic& model, const TracedPlane& plane) {
  const double wx = model.weights[0];
  const double wy = model.weights[1];
  std::vector<std::pair<double, double>> ends;
  if (wy != 0.0) {
    for (double x : {plane.x_min(), plane.x_max()}) {
      const double y = -(model.bias + wx * x) / wy;
      if (plane.y_min() <= y && y <= plane.y_max()) ends.emplace_back(x, y);
    }
  }
  if (wx != 0.0) {
    for (double y : {plane.y_min(), plane.y_max()}) {
      const double x = -(model.bias + wy * y) / wx;
      if (plane.x_min() < x && x < plane.x_max()) ends.emplace_back(x, y);
    }
  }
  if (ends.size() > 2) ends.resize(2);
  return ends;
}

// A value in hundredths, rounded half away from zero, so that it can be drawn as a bar.
int hundredths(double x) {
  const double scaled = x * 100.0;
  return scaled >= 0.0 ? static_cast<int>(scaled + 0.5) : -static_cast<int>(-scaled + 0.5);
}

std::vector<int> all_hundredths(const Vector& values) {
  std::vector<int> bars;
  for (double value : values) bars.push_back(hundredths(value));
  return bars;
}

void attack_row(TracedGrid& table, const std::string& label, double size, int percent, bool flipped) {
  const int row = table.add_row(label);
  table.set_real(row, 0, size);
  table.set(row, 1, percent);
  table.set_text(row, 2, flipped ? "yes" : "no");
  if (flipped) table.mark(row, 2, "target");
}

void run(const Json& input, Tracer& t) {
  const int dim = static_cast<int>(input["dim"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Data data = make_data(prng, input["data"], dim);
  const bool is_network = input["model"].as_string() == "network";
  std::unique_ptr<Model> owned;
  if (is_network) {
    owned = std::make_unique<Network>(dim, static_cast<int>(input["hidden"].as_int()), prng);
  } else {
    owned = std::make_unique<Logistic>(dim);
  }
  Model& model = *owned;
  t.legend("target", "Flipped");
  t.legend("pivot", "The point attacked");
  t.legend("done", "Gradient-sign step");
  t.legend("visited", "Random step");

  const bool flat = dim == 2;  // two inputs can be drawn as a picture; more are drawn as bars
  std::optional<TracedPlane> plane;
  std::vector<int> dots;
  if (flat) {
    plane.emplace(t.plane("points", input["plane"]));
    for (std::size_t k = 0; k < data.points.size(); k++) {
      dots.push_back(
          plane->add(data.points[k][0], data.points[k][1], std::nullopt, data.labels[k] == 1 ? "diamond" : "dot"));
    }
  }
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "training loss");
  chart.add("loss", 0, mean_loss(model, data));
  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double rate = input["rate"].as_double();
  for (int epoch = 1; epoch <= epochs; epoch++) {
    model.step(data.points, data.labels, rate);
    if (epoch % every == 0 || epoch == epochs) chart.add("loss", epoch, mean_loss(model, data));
  }
  int right = 0;
  for (std::size_t k = 0; k < data.points.size(); k++) {
    if (predicts(model, data.points[k]) == data.labels[k]) right++;
  }
  t.set("training accuracy %", static_cast<int>(right * 100.0 / static_cast<double>(data.points.size()) + 0.5));
  if (flat) {
    plane->set_field(33, 33, [&](double x, double y) { return fmath::sigmoid(model.score({x, y})); });
    if (!is_network) {
      const auto ends = boundary_line(static_cast<const Logistic&>(model), *plane);
      if (ends.size() == 2) plane->path("boundary", ends);
    }
  }

  const int target = pick_point(model, data, input["pick"].as_string());
  if (target < 0) {
    t.note("The classifier gets every point wrong: there is no correct answer to flip");
    return;
  }
  const Vector x = data.points[static_cast<std::size_t>(target)];
  const int label = data.labels[static_cast<std::size_t>(target)];
  const Vector slope = model.input_slope(x, label);
  Vector directions;
  for (double g : slope) directions.push_back(sign(g));
  TracedGrid table = t.table("attack", {}, {"step size", "true class %", "flipped"});
  const int before = true_class_percent(model, x, label);
  t.set("true class % before", before);
  std::optional<TracedArray> inputs;
  if (flat) {
    plane->mark(dots[static_cast<std::size_t>(target)], "pivot");
    t.note("The point attacked is a class " + std::to_string(label) + " point the classifier gives " +
           std::to_string(before) + "% to; the loss rises fastest along the gradient's signs");
  } else {
    inputs.emplace(t.array("input x 100", all_hundredths(x)));
    t.note("A class " + std::to_string(label) + " point with " + std::to_string(dim) + " inputs, given " +
           std::to_string(before) + "%; each bar is one input, in hundredths");
  }

  // Try steps of growing size along the signs of the gradient until the answer flips.
  double found = 0.0;
  int found_hundredths = 0;  // the step size as a whole number of hundredths, for the notes
  int mark = -1;
  for (const Json& entry : input["sizes"].as_array()) {
    const int step = static_cast<int>(entry.as_int());
    const double size = step / 100.0;
    const Vector there = moved(x, directions, size);
    const bool flipped = predicts(model, there) != label;
    attack_row(table, "sign step", size, true_class_percent(model, there, label), flipped);
    if (flat) {
      if (mark < 0) {
        mark = plane->add(there[0], there[1], "moved", label == 1 ? "diamond" : "dot");
      } else {
        plane->move(mark, there[0], there[1]);
      }
      plane->path("sign step", {{x[0], x[1]}, {there[0], there[1]}}, false, "done");
    }
    if (flipped) {
      found = size;
      found_hundredths = step;
      if (flat) plane->mark(mark, "target");
      break;
    }
  }
  if (found_hundredths == 0) {
    t.note("None of these step sizes flips the answer: this point is too far from the boundary for them");
    return;
  }
  t.set("smallest step that flips", found);

  std::optional<TracedPlot> walk;
  if (!flat) {
    // Change the inputs one at a time and watch the score: every change pushes it the same way.
    walk.emplace(t.plot("score", {"sign step", "random step"}, "inputs changed", "score (below 0 is class 0)"));
    Vector current = x;
    walk->add("sign step", 0, model.score(current));
    for (int i = 0; i < dim; i++) {
      const std::size_t at = static_cast<std::size_t>(i);
      current[at] = x[at] + found * directions[at];
      inputs->set(i, hundredths(current[at]));
      walk->add("sign step", i + 1, model.score(current));
    }
  }

  const int tries = static_cast<int>(input["random"].as_int());
  int flips = 0;
  for (int k = 0; k < tries; k++) {
    const Vector signs = random_signs(prng, dim);
    const Vector there = moved(x, signs, found);
    const bool flipped = predicts(model, there) != label;
    if (flipped) flips++;
    if (flat) {
      const std::string name = "random " + std::to_string(k + 1);
      attack_row(table, name, found, true_class_percent(model, there, label), flipped);
      plane->path(name, {{x[0], x[1]}, {there[0], there[1]}}, false, "visited");
    } else if (k == 0) {
      Vector current = x;
      walk->add("random step", 0, model.score(current));
      for (int i = 0; i < dim; i++) {
        current[static_cast<std::size_t>(i)] = there[static_cast<std::size_t>(i)];
        walk->add("random step", i + 1, model.score(current));
      }
    }
  }
  if (tries > 0) {
    t.set("random steps tried", tries);
    t.set("random steps that flipped", flips);
  }
  if (!flat && tries > 0) {
    t.note("Each input moved by " + std::to_string(found_hundredths) + " hundredths; all " + std::to_string(dim) +
           " changes push the score the same way and add up. Of " + std::to_string(tries) +
           " random steps of the same size, " + std::to_string(flips) + " flipped the answer");
  } else if (!flat) {
    t.note("Each input moved by " + std::to_string(found_hundredths) + " hundredths; all " + std::to_string(dim) +
           " changes push the score the same way and add up");
  } else if (tries > 0 && flips == 0) {
    t.note("None of " + std::to_string(tries) +
           " random steps of the same size flips the answer, though with only two coordinates about one in four "
           "would by chance");
  } else if (tries > 0) {
    t.note(std::to_string(tries - flips) + " of " + std::to_string(tries) +
           " random steps of the same size leave the answer alone; with only two coordinates, one random choice of "
           "signs in four is the gradient's own");
  } else {
    t.note("A step of " + std::to_string(found_hundredths) +
           " hundredths per coordinate is enough to carry the point across the boundary");
  }
}

ALGOVIZ_TOPIC("machine-learning/adversarial-examples", run)

}  // namespace
