// t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//
// First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
// space: a bell curve around each point, its width chosen so that every point has about `perplexity`
// effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
// with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
// pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

Matrix squared_distances(const Matrix& data) {
  const std::size_t n = data.size();
  Matrix result(n, Vector(n, 0.0));
  for (std::size_t i = 0; i < n; i++) {
    for (std::size_t j = 0; j < n; j++) {
      double total = 0.0;
      for (std::size_t d = 0; d < data[i].size(); d++) {
        const double diff = data[i][d] - data[j][d];
        total += diff * diff;
      }
      result[i][j] = total;
    }
  }
  return result;
}

// p_j|i proportional to exp(-beta * d_ij^2), and the entropy of that distribution in nats.
// Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
// exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell.
Vector conditional_row(const Vector& distances, std::size_t i, double beta, double& entropy) {
  double nearest = -1.0;
  for (std::size_t j = 0; j < distances.size(); j++) {
    if (j != i && (nearest < 0.0 || distances[j] < nearest)) nearest = distances[j];
  }
  Vector row;
  double total = 0.0;
  for (std::size_t j = 0; j < distances.size(); j++) {
    const double value = j == i ? 0.0 : fmath::exp(-beta * (distances[j] - nearest));
    row.push_back(value);
    total += value;
  }
  if (total == 0.0) {
    entropy = 0.0;  // a point with no neighbours at all
    return row;
  }
  double weighted = 0.0;
  for (std::size_t j = 0; j < distances.size(); j++) {
    row[j] = row[j] / total;
    weighted += (distances[j] - nearest) * row[j];
  }
  entropy = fmath::log(total) + beta * weighted;
  return row;
}

// Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity.
Vector calibrate(const Vector& distances, std::size_t i, double perplexity) {
  const double target = fmath::log(perplexity);  // perplexity 2^H in bits is e^H in nats
  double beta = 1.0;
  double low = 0.0;
  double high = -1.0;  // no upper bound found yet
  double entropy = 0.0;
  Vector row = conditional_row(distances, i, beta, entropy);
  for (int attempt = 0; attempt < 50; attempt++) {
    if (entropy - target < 1e-5 && target - entropy < 1e-5) break;
    if (entropy > target) {
      low = beta;  // too many neighbours: narrow the bell
      beta = high < 0.0 ? beta * 2.0 : (beta + high) / 2.0;
    } else {
      high = beta;  // too few: widen it
      beta = (beta + low) / 2.0;
    }
    row = conditional_row(distances, i, beta, entropy);
  }
  return row;
}

// The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs.
Matrix affinities(const Matrix& data, double perplexity, TracedGrid& table) {
  const std::size_t n = data.size();
  const Matrix distances = squared_distances(data);
  Matrix conditional;
  for (std::size_t i = 0; i < n; i++) conditional.push_back(calibrate(distances[i], i, perplexity));
  Matrix p(n, Vector(n, 0.0));
  for (std::size_t i = 0; i < n; i++) {
    for (std::size_t j = 0; j < n; j++) {
      p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * static_cast<double>(n));
      table.set_real(static_cast<int>(i), static_cast<int>(j), p[i][j]);
    }
  }
  return p;
}

// The unnormalised 1 / (1 + d^2) for every pair on the plane; their sum goes in `total`.
Matrix low_affinities(const TracedPlane& plane, const std::vector<int>& points, double& total) {
  const std::size_t n = points.size();
  Matrix kernel(n, Vector(n, 0.0));
  total = 0.0;
  for (std::size_t i = 0; i < n; i++) {
    for (std::size_t j = 0; j < n; j++) {
      if (i != j) {
        const double dx = plane.x(points[i]) - plane.x(points[j]);
        const double dy = plane.y(points[i]) - plane.y(points[j]);
        kernel[i][j] = 1.0 / (1.0 + dx * dx + dy * dy);
        total += kernel[i][j];
      }
    }
  }
  return kernel;
}

// KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods.
double divergence(const Matrix& p, const Matrix& kernel, double total) {
  double result = 0.0;
  for (std::size_t i = 0; i < p.size(); i++) {
    for (std::size_t j = 0; j < p.size(); j++) {
      if (i != j && p[i][j] > 0.0) result += p[i][j] * fmath::log(p[i][j] * total / kernel[i][j]);
    }
  }
  return result;
}

// One step of gradient descent with momentum. Returns the divergence before the step.
double step(const Matrix& p, TracedPlane& plane, const std::vector<int>& points, Matrix& velocity, double rate,
            double momentum, double exaggeration) {
  const std::size_t n = points.size();
  double total = 0.0;
  const Matrix kernel = low_affinities(plane, points, total);
  const double loss = divergence(p, kernel, total);
  Matrix gradients;
  for (std::size_t i = 0; i < n; i++) {
    double gx = 0.0;
    double gy = 0.0;
    for (std::size_t j = 0; j < n; j++) {
      if (i != j) {
        // 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
        const double strength = 4.0 * (exaggeration * p[i][j] - kernel[i][j] / total) * kernel[i][j];
        gx += strength * (plane.x(points[i]) - plane.x(points[j]));
        gy += strength * (plane.y(points[i]) - plane.y(points[j]));
      }
    }
    gradients.push_back({gx, gy});
  }
  for (std::size_t i = 0; i < n; i++) {
    velocity[i][0] = momentum * velocity[i][0] - rate * gradients[i][0];
    velocity[i][1] = momentum * velocity[i][1] - rate * gradients[i][1];
    plane.move(points[i], plane.x(points[i]) + velocity[i][0], plane.y(points[i]) + velocity[i][1]);
  }
  return loss;
}

void run(const Json& input, Tracer& t) {
  Matrix data;
  for (const Json& row : input["data"].as_array()) {
    Vector values;
    for (const Json& value : row.as_array()) values.push_back(value.as_double());
    data.push_back(values);
  }
  std::vector<std::string> names;
  for (const Json& name : input["names"].as_array()) names.push_back(name.as_string());
  const std::size_t n = data.size();
  TracedGrid table = t.table("affinity", names, names);
  const Matrix p = affinities(data, input["perplexity"].as_double(), table);

  TracedPlane plane = t.plane("layout", input["plane"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<int> points;
  for (std::size_t i = 0; i < n; i++) {
    const double x = prng.next_gaussian() * 0.1;
    const double y = prng.next_gaussian() * 0.1;
    const int point = plane.add(x, y, names[i]);
    plane.group(point, static_cast<int>(input["groups"][i].as_int()));
    points.push_back(point);
  }
  TracedPlot chart = t.plot("divergence", {"KL divergence"}, "iteration", "KL(P || Q)");

  Matrix velocity(n, Vector(2, 0.0));
  const int iterations = static_cast<int>(input["iterations"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const int early = static_cast<int>(input["early"].as_int());
  const double rate = input["rate"].as_double();
  const double momentum = input["momentum"].as_double();
  t.set("exaggeration", input["exaggeration"].as_double());
  t.pause();  // the layout is redrawn only every few iterations
  for (int k = 1; k <= iterations; k++) {
    const double exaggeration = k <= early ? input["exaggeration"].as_double() : 1.0;
    if (k == early + 1) {
      t.resume();
      t.set("exaggeration", 1.0);
      t.note("Early exaggeration ends: the affinities p are no longer multiplied");
      t.pause();
    }
    const double loss = step(p, plane, points, velocity, rate, momentum, exaggeration);
    if (k % every == 0 || k == iterations) {
      t.resume();
      t.set("iteration", k);
      for (std::size_t i = 0; i < n; i++) plane.move(points[i], plane.x(points[i]), plane.y(points[i]));
      chart.add("KL divergence", k, loss);
      t.pause();
    }
  }
  t.resume();
}

ALGOVIZ_TOPIC("machine-learning/t-sne", run)

}  // namespace
