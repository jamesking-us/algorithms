// Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//
// The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
// together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
// has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
// minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
// column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

const double RADIUS = 0.6;  // a unit's dot is drawn this far along its direction, inside the ring of feature labels
const double MATCH = 0.99;  // a unit within about 8 degrees of a feature's direction (cosine 0.99) has found it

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

// A unit vector for each angle, given in degrees.
Matrix feature_directions(const Json& angles) {
  Matrix directions;
  for (const Json& degrees : angles.as_array()) {
    const double turn = degrees.as_double() * fmath::PI / 180.0;
    directions.push_back({fmath::cos(turn), fmath::sin(turn)});
  }
  return directions;
}

// Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is their weighted sum.
Matrix make_activations(Prng& prng, int count, const Matrix& directions, double sparsity) {
  Matrix points;
  for (int n = 0; n < count; n++) {
    double x = 0.0;
    double y = 0.0;
    for (const Vector& direction : directions) {
      const double value = prng.next_double();
      const double keep = prng.next_double();
      if (keep >= sparsity) {
        x += value * direction[0];
        y += value * direction[1];
      }
    }
    points.push_back({x, y});
  }
  return points;
}

// `units` hidden ReLU units between two numbers in and two numbers out.
struct Autoencoder {
  Matrix decoder;  // one direction per unit, kept one unit long
  Matrix encoder;
  Vector bias;

  Autoencoder(int units, Prng& prng) : bias(static_cast<std::size_t>(units), 0.0) {
    for (int j = 0; j < units; j++) {
      const double x = prng.next_gaussian();
      const double y = prng.next_gaussian();
      const double length = square_root(x * x + y * y);
      if (length > 0.0) {
        decoder.push_back({x / length, y / length});
      } else {
        decoder.push_back({1.0, 0.0});
      }
    }
    // Each unit starts by reading along the direction it writes.
    encoder = decoder;
  }

  // f = ReLU(E·x + b): how strongly each unit fires on this point.
  Vector encode(const Vector& point) const {
    Vector code;
    for (std::size_t j = 0; j < bias.size(); j++) {
      const double total = bias[j] + encoder[j][0] * point[0] + encoder[j][1] * point[1];
      code.push_back(total > 0.0 ? total : 0.0);
    }
    return code;
  }

  // x' = D·f: every firing unit adds its direction, scaled by how strongly it fires.
  Vector decode(const Vector& code) const {
    double x = 0.0;
    double y = 0.0;
    for (std::size_t j = 0; j < code.size(); j++) {
      x += code[j] * decoder[j][0];
      y += code[j] * decoder[j][1];
    }
    return {x, y};
  }

  // One step of gradient descent on squared error + penalty · (sum of the code), over all the points.
  void step(const Matrix& points, double penalty, double rate) {
    const std::size_t units = bias.size();
    Matrix encoder_slope(units, Vector(2, 0.0));
    Matrix decoder_slope(units, Vector(2, 0.0));
    Vector bias_slope(units, 0.0);
    for (const Vector& point : points) {
      const Vector code = encode(point);
      const Vector rebuilt = decode(code);
      const double error_x = 2.0 * (rebuilt[0] - point[0]);
      const double error_y = 2.0 * (rebuilt[1] - point[1]);
      for (std::size_t j = 0; j < units; j++) {
        if (code[j] > 0.0) {
          decoder_slope[j][0] += error_x * code[j];
          decoder_slope[j][1] += error_y * code[j];
          // The penalty pulls every firing unit down by the same amount, however strongly it fires.
          const double back = error_x * decoder[j][0] + error_y * decoder[j][1] + penalty;
          encoder_slope[j][0] += back * point[0];
          encoder_slope[j][1] += back * point[1];
          bias_slope[j] += back;
        }
      }
    }
    const double count = static_cast<double>(points.size());
    for (std::size_t j = 0; j < units; j++) {
      encoder[j][0] -= rate * encoder_slope[j][0] / count;
      encoder[j][1] -= rate * encoder_slope[j][1] / count;
      bias[j] -= rate * bias_slope[j] / count;
      const double x = decoder[j][0] - rate * decoder_slope[j][0] / count;
      const double y = decoder[j][1] - rate * decoder_slope[j][1] / count;
      // Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
      const double length = square_root(x * x + y * y);
      if (length > 0.0) decoder[j] = {x / length, y / length};
    }
  }
};

// What the autoencoder does on the points: how well it rebuilds them and how many units it uses.
struct Measures {
  std::vector<int> fired;  // the number of points each unit fires on
  double error = 0.0;      // mean squared distance between a point and its rebuilt copy
  double active = 0.0;     // mean number of units firing on a point

  Measures(const Autoencoder& model, const Matrix& points) : fired(model.bias.size(), 0) {
    double total = 0.0;
    int firing = 0;
    for (const Vector& point : points) {
      const Vector code = model.encode(point);
      const Vector rebuilt = model.decode(code);
      total += (rebuilt[0] - point[0]) * (rebuilt[0] - point[0]) + (rebuilt[1] - point[1]) * (rebuilt[1] - point[1]);
      for (std::size_t j = 0; j < fired.size(); j++) {
        if (code[j] > 0.0) {
          fired[j]++;
          firing++;
        }
      }
    }
    error = total / static_cast<double>(points.size());
    active = static_cast<double>(firing) / static_cast<double>(points.size());
  }
};

// The cosine of the angle between two unit vectors.
double cosine(const Vector& a, const Vector& b) { return a[0] * b[0] + a[1] * b[1]; }

// The feature whose direction is closest to this unit's (the largest cosine; the first one on a tie).
std::size_t nearest_feature(const Vector& direction, const Matrix& features) {
  std::size_t best = 0;
  for (std::size_t i = 1; i < features.size(); i++) {
    if (cosine(direction, features[i]) > cosine(direction, features[best])) best = i;
  }
  return best;
}

// A share as a whole percentage, rounded half away from zero.
int percent(double share) {
  const double scaled = share * 100.0;
  return scaled >= 0.0 ? static_cast<int>(scaled + 0.5) : -static_cast<int>(-scaled + 0.5);
}

// Most of the movement is early: show every `every` epochs for the first ten times, then a tenth as often.
bool is_shown(int epoch, int every, int epochs) {
  if (epoch == epochs) return true;
  if (epoch <= 10 * every) return epoch % every == 0;
  return epoch % (10 * every) == 0;
}

// Move each unit's dot to where its direction points now.
void draw(const Autoencoder& model, TracedPlane& plane, const std::vector<int>& dots) {
  for (std::size_t j = 0; j < dots.size(); j++) {
    plane.move(dots[j], RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1]);
  }
}

struct Tally {
  int found = 0;  // features some living unit points along
  int dead = 0;   // units that never fire
};

// Fill the table of units; return how many features were found and how many units never fire.
Tally report(const Autoencoder& model, const Measures& measures, const Matrix& features,
             const std::vector<std::string>& names, std::size_t count, TracedGrid& table, TracedPlane& plane,
             const std::vector<int>& dots) {
  std::vector<bool> found(features.size(), false);
  Tally tally;
  for (std::size_t j = 0; j < dots.size(); j++) {
    const int row = static_cast<int>(j);
    const std::size_t nearest = nearest_feature(model.decoder[j], features);
    const double closeness = cosine(model.decoder[j], features[nearest]);
    table.set_text(row, 0, names[nearest]);
    table.set(row, 1, percent(closeness));
    table.set(row, 2, percent(static_cast<double>(measures.fired[j]) / static_cast<double>(count)));
    if (measures.fired[j] == 0) {
      tally.dead++;
      table.mark(row, 2, "target");
      plane.mark(dots[j], "target");
    } else if (closeness >= MATCH) {
      found[nearest] = true;
      table.mark(row, 0, "done");
      plane.mark(dots[j], "done");
    }
  }
  for (bool hit : found) {
    if (hit) tally.found++;
  }
  return tally;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> names;
  for (const Json& name : input["names"].as_array()) names.push_back(name.as_string());
  const Matrix features = feature_directions(input["angles"]);
  const int units = static_cast<int>(input["units"].as_int());
  const double penalty = input["penalty"].as_double();
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Matrix points =
      make_activations(prng, static_cast<int>(input["examples"].as_int()), features, input["sparsity"].as_double());
  Autoencoder model(units, prng);
  t.legend("done", "On a feature's direction");
  t.legend("target", "Dead unit");

  TracedPlane plane = t.plane("directions", input["plane"]);
  for (std::size_t i = 0; i < features.size(); i++) {
    plane.add(features[i][0], features[i][1], names[i], "diamond");
    plane.path(names[i], {{0.0, 0.0}, {features[i][0], features[i][1]}});
  }
  std::vector<int> dots;
  std::vector<std::string> unit_names;
  for (int j = 0; j < units; j++) {
    const std::size_t at = static_cast<std::size_t>(j);
    unit_names.push_back("u" + std::to_string(j + 1));
    dots.push_back(plane.add(RADIUS * model.decoder[at][0], RADIUS * model.decoder[at][1], unit_names.back()));
  }
  TracedPlot error_chart = t.plot("error", {"error"}, "epoch", "reconstruction error");
  TracedPlot active_chart = t.plot("active", {"active"}, "epoch", "units firing per point");
  t.set("penalty", penalty);
  t.set("epoch", 0);
  Measures measures(model, points);
  error_chart.add("error", 0, measures.error);
  active_chart.add("active", 0, measures.active);

  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double rate = input["rate"].as_double();
  for (int epoch = 1; epoch <= epochs; epoch++) {
    model.step(points, penalty, rate);
    if (is_shown(epoch, every, epochs)) {
      t.set("epoch", epoch);
      draw(model, plane, dots);
      measures = Measures(model, points);
      error_chart.add("error", epoch, measures.error);
      active_chart.add("active", epoch, measures.active);
    }
  }

  TracedGrid table = t.table("units", unit_names, {"nearest", "cosine %", "fires %"});
  const Tally tally = report(model, measures, features, names, points.size(), table, plane, dots);
  const int count = static_cast<int>(features.size());
  t.set("features found", tally.found);
  t.set("dead units", tally.dead);
  if (tally.dead == units) {
    t.note("Every unit is dead: none fires on any point, so every point is rebuilt as the origin");
  } else if (penalty == 0.0) {
    t.note("With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature");
  } else if (tally.found == count) {
    t.note("All " + std::to_string(tally.found) +
           " hidden directions are found, each by a unit of its own");
  } else if (units < count) {
    t.note(std::to_string(units) + " units cannot give " + std::to_string(count) +
           " features a direction each. Features found: " + std::to_string(tally.found) +
           "; the other units sit between features or never fire");
  } else {
    t.note(std::to_string(tally.found) + " of " + std::to_string(count) + " hidden directions are found; " +
           std::to_string(tally.dead) + " of " + std::to_string(units) + " units are dead");
  }
}

ALGOVIZ_TOPIC("machine-learning/sparse-autoencoder", run)

}  // namespace
