// Contrastive learning: pull the two views of each item together and push every other item away.
//
// Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
// product of their embeddings. For each view the loss is a softmax over all the other views, at a
// temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
// circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vec = std::array<double, 2>;
using Embeddings = std::vector<Vec>;

// Newton's method for the square root, written out so every language rounds the same way.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int k = 0; k < 60; k++) guess = 0.5 * (guess + x / guess);
  return guess;
}

// The unit vector in the direction of v.
Vec onto_circle(const Vec& v) {
  const double length = square_root(v[0] * v[0] + v[1] * v[1]);
  return {v[0] / length, v[1] / length};
}

// The dot product of two unit vectors: the cosine of the angle between them.
double similarity(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1]; }

// Views 2k and 2k+1 are the two views of item k.
std::size_t partner(std::size_t view) { return view % 2 == 0 ? view + 1 : view - 1; }

// The softmax over every view but i itself of similarity / temperature: how hard i looks at each.
std::vector<double> attention(const Embeddings& u, std::size_t i, double temperature) {
  std::vector<double> scores;
  for (std::size_t k = 0; k < u.size(); k++) scores.push_back(similarity(u[i], u[k]) / temperature);
  double top = scores[partner(i)];
  for (std::size_t k = 0; k < u.size(); k++) {
    if (k != i && scores[k] > top) top = scores[k];
  }
  std::vector<double> weights;
  for (std::size_t k = 0; k < u.size(); k++) weights.push_back(k == i ? 0.0 : fmath::exp(scores[k] - top));
  double total = 0.0;
  for (double w : weights) total += w;
  for (double& w : weights) w = w / total;
  return weights;
}

// The mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T.
double loss(const Embeddings& u, double temperature, bool push) {
  double total = 0.0;
  for (std::size_t i = 0; i < u.size(); i++) {
    if (push) {
      total -= fmath::log(attention(u, i, temperature)[partner(i)]);
    } else {
      total -= similarity(u[i], u[partner(i)]) / temperature;
    }
  }
  return total / static_cast<double>(u.size());
}

// The slope of the loss with respect to each embedding.
// The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
// negative for the partner (raise that similarity), positive for everyone else (lower it).
Embeddings slopes(const Embeddings& u, double temperature, bool push) {
  const std::size_t n = u.size();
  Embeddings result(n, Vec{0.0, 0.0});
  for (std::size_t i = 0; i < n; i++) {
    const std::vector<double> p = push ? attention(u, i, temperature) : std::vector<double>(n, 0.0);
    for (std::size_t k = 0; k < n; k++) {
      if (k == i) continue;
      const double rate = (p[k] - (k == partner(i) ? 1.0 : 0.0)) / (temperature * static_cast<double>(n));
      // s(i, k) = u[i] . u[k] depends on both ends.
      result[i][0] += rate * u[k][0];
      result[i][1] += rate * u[k][1];
      result[k][0] += rate * u[i][0];
      result[k][1] += rate * u[i][1];
    }
  }
  return result;
}

// One step of gradient descent, then every embedding is put back on the circle.
void step(Embeddings& u, double temperature, bool push, double rate) {
  const Embeddings g = slopes(u, temperature, push);
  for (std::size_t i = 0; i < u.size(); i++) {
    u[i] = onto_circle({u[i][0] - rate * g[i][0], u[i][1] - rate * g[i][1]});
  }
}

// The mean similarity of a view and its partner: 1 when every pair has met.
double own_pair(const Embeddings& u) {
  double total = 0.0;
  for (std::size_t i = 0; i < u.size(); i++) total += similarity(u[i], u[partner(i)]);
  return total / static_cast<double>(u.size());
}

// The mean, over views, of the similarity to the closest view of a different item.
double nearest_other(const Embeddings& u) {
  double total = 0.0;
  for (std::size_t i = 0; i < u.size(); i++) {
    double best = -1.0;
    for (std::size_t k = 0; k < u.size(); k++) {
      if (k != i && k != partner(i)) best = std::max(best, similarity(u[i], u[k]));
    }
    total += best;
  }
  return total / static_cast<double>(u.size());
}

// Points around the unit circle, for the picture only.
std::vector<std::pair<double, double>> circle(int segments) {
  std::vector<std::pair<double, double>> points;
  for (int k = 0; k < segments; k++) {
    const double angle = 2.0 * fmath::PI * k / segments;
    points.emplace_back(fmath::cos(angle), fmath::sin(angle));
  }
  return points;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> names;
  for (const Json& name : input["items"].as_array()) names.push_back(name.as_string());
  const double temperature = input["temperature"].as_double();
  const bool push = input["push"].as_bool();
  const double start_spread = input["start_spread"].as_double();
  const double rate = input["rate"].as_double();
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  // An untrained start: every embedding is the same direction plus a little noise.
  Embeddings u;
  for (std::size_t i = 0; i < 2 * names.size(); i++) {
    const double dx = prng.next_gaussian() * start_spread;
    const double dy = prng.next_gaussian() * start_spread;
    u.push_back(onto_circle({1.0 + dx, dy}));
  }

  TracedPlane plane = t.plane("embeddings", input["plane"]);
  plane.path("unit circle", circle(48), true);
  std::vector<int> points;
  for (std::size_t i = 0; i < u.size(); i++) {
    const int point = plane.add(u[i][0], u[i][1], names[i / 2] + std::to_string(i % 2 + 1));
    plane.group(point, static_cast<int>(i / 2));
    points.push_back(point);
  }
  TracedPlot chart = t.plot("similarity", {"own pair", "nearest other item"}, "epoch", "similarity");
  TracedPlot loss_chart = t.plot("loss", {"loss"}, "epoch", "loss");
  t.set("temperature", temperature);
  t.set("epoch", 0);
  chart.add("own pair", 0, own_pair(u));
  chart.add("nearest other item", 0, nearest_other(u));
  loss_chart.add("loss", 0, loss(u, temperature, push));
  if (!push) t.note("The push-apart term is switched off: only the pull between the two views of an item is left");

  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  for (int epoch = 1; epoch <= epochs; epoch++) {
    step(u, temperature, push, rate);
    if (epoch % every == 0 || epoch == epochs) {
      t.set("epoch", epoch);
      for (std::size_t i = 0; i < u.size(); i++) plane.move(points[i], u[i][0], u[i][1]);
      chart.add("own pair", epoch, own_pair(u));
      chart.add("nearest other item", epoch, nearest_other(u));
      loss_chart.add("loss", epoch, loss(u, temperature, push));
    }
  }

  const double pair = own_pair(u);
  const double other = nearest_other(u);
  t.set("own pair", pair);
  t.set("nearest other item", other);
  // With the items spread evenly round the circle, neighbours would be this similar and no more.
  const double even = fmath::cos(2.0 * fmath::PI / static_cast<double>(names.size()));
  if (other > 0.9) {
    t.note("Other items are as close as the partner: the embedding cannot tell items apart");
  } else if (pair > 0.9 && other > even + 0.15) {
    t.note("Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak");
  } else if (pair > 0.9) {
    t.note("Each pair has met and the items stand apart: similarity now means same item");
  } else {
    t.note("The pairs have not met yet");
  }
}

ALGOVIZ_TOPIC("machine-learning/contrastive-learning", run)

}  // namespace
