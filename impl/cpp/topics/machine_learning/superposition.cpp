// Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//
// The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
// Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
// b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
// weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

// Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1.
Matrix make_examples(Prng& prng, int count, std::size_t features, double sparsity) {
  Matrix examples;
  for (int n = 0; n < count; n++) {
    Vector x;
    for (std::size_t i = 0; i < features; i++) {
      const double value = prng.next_double();
      const double keep = prng.next_double();
      x.push_back(keep >= sparsity ? value : 0.0);
    }
    examples.push_back(x);
  }
  return examples;
}

// W has one row per hidden dimension and one column per feature; b has one bias per feature.
struct ToyModel {
  Matrix w;
  Vector b;
  Matrix w_velocity;
  Vector b_velocity;

  ToyModel(std::size_t features, std::size_t hidden, Prng& prng, double scale)
      : w(hidden, Vector(features, 0.0)),
        b(features, 0.0),
        w_velocity(hidden, Vector(features, 0.0)),
        b_velocity(features, 0.0) {
    for (std::size_t k = 0; k < hidden; k++) {
      for (std::size_t i = 0; i < features; i++) {
        const double draw = prng.next_gaussian();
        w[k][i] = draw * scale;
      }
    }
  }

  // h = W·x: every feature present adds its own direction, scaled by its value.
  Vector squeeze(const Vector& x) const {
    Vector h;
    for (const Vector& row : w) {
      double total = 0.0;
      for (std::size_t i = 0; i < x.size(); i++) total += row[i] * x[i];
      h.push_back(total);
    }
    return h;
  }

  // Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias.
  Vector scores(const Vector& h) const {
    Vector z;
    for (std::size_t i = 0; i < b.size(); i++) {
      double total = b[i];
      for (std::size_t k = 0; k < h.size(); k++) total += w[k][i] * h[k];
      z.push_back(total);
    }
    return z;
  }

  // x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features.
  Vector rebuild(const Vector& x) const {
    Vector y = scores(squeeze(x));
    for (double& value : y) {
      if (!(value > 0.0)) value = 0.0;
    }
    return y;
  }

  // The squared error of the rebuilt features, each weighted by its importance, averaged over examples.
  double loss(const Matrix& examples, const Vector& importance) const {
    double total = 0.0;
    for (const Vector& x : examples) {
      const Vector y = rebuild(x);
      for (std::size_t i = 0; i < x.size(); i++) total += importance[i] * (y[i] - x[i]) * (y[i] - x[i]);
    }
    return total / static_cast<double>(examples.size());
  }

  // One step of gradient descent with momentum on all the examples.
  void step(const Matrix& examples, const Vector& importance, double rate, double momentum) {
    const std::size_t features = b.size();
    const std::size_t hidden = w.size();
    Matrix w_slope(hidden, Vector(features, 0.0));
    Vector b_slope(features, 0.0);
    for (const Vector& x : examples) {
      const Vector h = squeeze(x);
      const Vector z = scores(h);
      // The slope of the loss at each output; a ReLU that is switched off passes nothing back.
      Vector delta;
      for (std::size_t i = 0; i < features; i++) {
        delta.push_back(z[i] > 0.0 ? 2.0 * importance[i] * (z[i] - x[i]) : 0.0);
      }
      for (std::size_t i = 0; i < features; i++) b_slope[i] += delta[i];
      for (std::size_t k = 0; k < hidden; k++) {
        double back = 0.0;  // the error as seen from hidden dimension k
        for (std::size_t i = 0; i < features; i++) back += w[k][i] * delta[i];
        for (std::size_t i = 0; i < features; i++) {
          // W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
          w_slope[k][i] += h[k] * delta[i] + back * x[i];
        }
      }
    }
    const double count = static_cast<double>(examples.size());
    for (std::size_t k = 0; k < hidden; k++) {
      for (std::size_t i = 0; i < features; i++) {
        w_velocity[k][i] = momentum * w_velocity[k][i] - rate * w_slope[k][i] / count;
        w[k][i] += w_velocity[k][i];
      }
    }
    for (std::size_t i = 0; i < features; i++) {
      b_velocity[i] = momentum * b_velocity[i] - rate * b_slope[i] / count;
      b[i] += b_velocity[i];
    }
  }

  // (WᵀW)[i][j]: how strongly feature j shows up in the output for feature i.
  double overlap(std::size_t i, std::size_t j) const {
    double total = 0.0;
    for (const Vector& row : w) total += row[i] * row[j];
    return total;
  }
};

// Each feature's direction as a point with a line from the origin.
void draw(const ToyModel& model, const std::vector<std::string>& names, TracedPlane& plane,
          const std::vector<int>& points) {
  for (std::size_t i = 0; i < points.size(); i++) {
    const double x = model.w[0][i];
    const double y = model.w[1][i];
    plane.move(points[i], x, y);
    plane.path(names[i], {{0.0, 0.0}, {x, y}});
  }
}

// Features whose direction is at least half a unit long: the model rebuilds these.
int count_kept(const ToyModel& model) {
  int kept = 0;
  for (std::size_t i = 0; i < model.b.size(); i++) {
    if (model.overlap(i, i) >= 0.25) kept++;
  }
  return kept;
}

// x rounded to two decimals, so that the table shows short numbers.
double two_decimals(double x) {
  const double scaled = x * 100.0;
  const long long whole =
      scaled >= 0.0 ? static_cast<long long>(scaled + 0.5) : -static_cast<long long>(-scaled + 0.5);
  return static_cast<double>(whole) / 100.0;
}

// W transpose W, and the biases in a last column.
void show_overlap(const ToyModel& model, TracedGrid& table) {
  const int features = static_cast<int>(model.b.size());
  for (int i = 0; i < features; i++) {
    for (int j = 0; j < features; j++) {
      table.set_real(i, j, two_decimals(model.overlap(static_cast<std::size_t>(i), static_cast<std::size_t>(j))));
    }
    table.set_real(i, features, two_decimals(model.b[static_cast<std::size_t>(i)]));
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> names;
  for (const Json& name : input["names"].as_array()) names.push_back(name.as_string());
  Vector importance;
  for (const Json& weight : input["importance"].as_array()) importance.push_back(weight.as_double());
  const std::size_t features = names.size();
  const double sparsity = input["sparsity"].as_double();
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Matrix examples = make_examples(prng, static_cast<int>(input["examples"].as_int()), features, sparsity);
  ToyModel model(features, 2, prng, input["start"].as_double());

  TracedPlane plane = t.plane("directions", input["plane"]);
  std::vector<int> points;
  for (std::size_t i = 0; i < features; i++) {
    const int point = plane.add(model.w[0][i], model.w[1][i], names[i]);
    plane.group(point, static_cast<int>(i));
    plane.path(names[i], {{0.0, 0.0}, {model.w[0][i], model.w[1][i]}});
    points.push_back(point);
  }
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "weighted squared error");
  t.set("sparsity", sparsity);
  t.set("epoch", 0);
  chart.add("loss", 0, model.loss(examples, importance));

  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double rate = input["rate"].as_double();
  const double momentum = input["momentum"].as_double();
  for (int epoch = 1; epoch <= epochs; epoch++) {
    model.step(examples, importance, rate, momentum);
    if (epoch % every == 0 || epoch == epochs) {
      t.set("epoch", epoch);
      draw(model, names, plane, points);
      chart.add("loss", epoch, model.loss(examples, importance));
    }
  }

  // W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
  std::vector<std::string> columns = names;
  columns.push_back("bias");
  TracedGrid table = t.table("overlap", names, columns);
  show_overlap(model, table);
  const int kept = count_kept(model);
  t.set("features kept", kept);
  if (kept > 2) {
    t.note(std::to_string(kept) +
           " features share 2 dimensions: they cannot all be at right angles, so some of them overlap");
  } else {
    t.note(std::to_string(kept) + " of " + std::to_string(features) +
           " features keep a direction; the others are left with almost none");
  }
}

ALGOVIZ_TOPIC("machine-learning/superposition", run)

}  // namespace
