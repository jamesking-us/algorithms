// Active learning: let the model choose which points to have labelled, one at a time.
//
// A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
// to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
// least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
// unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Pool {
  std::vector<double> xs, ys;
  std::vector<int> labels;
};

// Points scattered around each cluster's centre, each with its cluster's class.
Pool make_pool(Prng& prng, const Json& clusters) {
  Pool pool;
  for (const Json& cluster : clusters.as_array()) {
    const int count = static_cast<int>(cluster["count"].as_int());
    for (int n = 0; n < count; n++) {
      const double dx = prng.next_gaussian();
      const double dy = prng.next_gaussian();
      pool.xs.push_back(cluster["x"].as_double() + cluster["spread"].as_double() * dx);
      pool.ys.push_back(cluster["y"].as_double() + cluster["spread"].as_double() * dy);
      pool.labels.push_back(static_cast<int>(cluster["label"].as_int()));
    }
  }
  return pool;
}

// Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the two
// weights keeps them finite when the labelled points can be split perfectly.
std::vector<double> fit(const Pool& pool, const std::vector<int>& chosen, int steps, double rate, double penalty) {
  std::vector<double> w = {0.0, 0.0, 0.0};
  const auto n = static_cast<double>(chosen.size());
  for (int step = 0; step < steps; step++) {
    std::vector<double> slope = {0.0, 0.0, 0.0};
    for (int k : chosen) {
      const auto i = static_cast<std::size_t>(k);
      const double error = fmath::sigmoid(w[0] + w[1] * pool.xs[i] + w[2] * pool.ys[i]) - pool.labels[i];
      slope[0] += error;
      slope[1] += error * pool.xs[i];
      slope[2] += error * pool.ys[i];
    }
    w[0] -= rate * slope[0] / n;
    w[1] -= rate * (slope[1] / n + penalty * w[1]);
    w[2] -= rate * (slope[2] / n + penalty * w[2]);
  }
  return w;
}

// The percentage of the whole pool the model classifies correctly.
int accuracy(const std::vector<double>& w, const Pool& pool) {
  int right = 0;
  for (std::size_t k = 0; k < pool.xs.size(); k++) {
    if ((w[0] + w[1] * pool.xs[k] + w[2] * pool.ys[k] >= 0.0) == (pool.labels[k] == 1)) right++;
  }
  return 100 * right / static_cast<int>(pool.xs.size());
}

// Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found.
std::vector<std::pair<double, double>> boundary(const std::vector<double>& w, const TracedPlane& plane) {
  std::vector<std::pair<double, double>> ends;
  if (w[2] != 0.0) {
    for (double x : {plane.x_min(), plane.x_max()}) {
      const double y = -(w[0] + w[1] * x) / w[2];
      if (plane.y_min() <= y && y <= plane.y_max()) ends.emplace_back(x, y);
    }
  }
  if (w[1] != 0.0) {
    for (double y : {plane.y_min(), plane.y_max()}) {
      const double x = -(w[0] + w[2] * y) / w[1];
      if (plane.x_min() < x && x < plane.x_max()) ends.emplace_back(x, y);
    }
  }
  if (ends.size() > 2) ends.resize(2);
  return ends;
}

// The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie).
int most_uncertain(const std::vector<double>& w, const Pool& pool, const std::vector<bool>& labelled) {
  int best = -1;
  double best_margin = 0.0;
  for (std::size_t k = 0; k < pool.xs.size(); k++) {
    if (labelled[k]) continue;
    double margin = w[0] + w[1] * pool.xs[k] + w[2] * pool.ys[k];
    margin = margin >= 0.0 ? margin : -margin;
    if (best < 0 || margin < best_margin) {
      best = static_cast<int>(k);
      best_margin = margin;
    }
  }
  return best;
}

// An unlabelled point chosen at random.
int any_unlabelled(Prng& prng, const std::vector<bool>& labelled) {
  std::vector<int> left;
  for (std::size_t k = 0; k < labelled.size(); k++) {
    if (!labelled[k]) left.push_back(static_cast<int>(k));
  }
  return left[static_cast<std::size_t>(prng.next_int(static_cast<int>(left.size())))];
}

int first_of(const std::vector<int>& labels, int label) {
  return static_cast<int>(std::find(labels.begin(), labels.end(), label) - labels.begin());
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Pool pool = make_pool(prng, input["clusters"]);
  const int steps = static_cast<int>(input["steps"].as_int());
  const double rate = input["rate"].as_double();
  const double penalty = input["penalty"].as_double();
  const int queries = static_cast<int>(input["queries"].as_int());
  const int size = static_cast<int>(pool.xs.size());
  t.legend("done", "Asked by uncertainty sampling");
  t.legend("frontier", "Asked by random sampling");

  TracedPlane plane = t.plane("pool", input["plane"]);
  for (int k = 0; k < size; k++) plane.add(pool.xs[static_cast<std::size_t>(k)], pool.ys[static_cast<std::size_t>(k)]);
  TracedPlot chart =
      t.plot("accuracy on the pool", {"uncertainty", "random"}, "labels", "accuracy %", {.y_min = 0, .y_max = 100});
  std::vector<int> all;
  for (int k = 0; k < size; k++) all.push_back(k);
  const std::vector<double> everything = fit(pool, all, steps, rate, penalty);
  const int best = accuracy(everything, pool);
  chart.reference("every label", best);

  // Both strategies start from the same two labels: the first point of each class.
  const std::vector<int> first = {first_of(pool.labels, 0), first_of(pool.labels, 1)};
  std::vector<std::vector<int>> asked = {first, first};
  std::vector<std::vector<bool>> labelled(2, std::vector<bool>(static_cast<std::size_t>(size), false));
  for (int k : first) {
    labelled[0][static_cast<std::size_t>(k)] = true;
    labelled[1][static_cast<std::size_t>(k)] = true;
    plane.group(k, pool.labels[static_cast<std::size_t>(k)]);
    plane.mark(k, "done");
  }
  const std::vector<std::string> names = {"uncertainty", "random"};
  std::vector<int> reached = {0, 0};  // how many labels each strategy needed to come within 2 points of the every-label model
  t.note("One labelled point of each class to start. Each round both strategies fit a logistic regression and ask "
         "for one more label");
  for (int round = 0; round <= queries; round++) {
    for (std::size_t s = 0; s < 2; s++) {
      const std::vector<double> w = fit(pool, asked[s], steps, rate, penalty);
      plane.path(names[s] + " boundary", boundary(w, plane), false, s == 0 ? "path" : "frontier");
      const int score = accuracy(w, pool);
      const int count = static_cast<int>(asked[s].size());
      chart.add(names[s], count, score);
      if (reached[s] == 0 && score >= best - 2) reached[s] = count;
      if (round == queries) continue;
      const int k = s == 0 ? most_uncertain(w, pool, labelled[s]) : any_unlabelled(prng, labelled[s]);
      const auto i = static_cast<std::size_t>(k);
      labelled[s][i] = true;
      asked[s].push_back(k);
      plane.group(k, pool.labels[i]);
      if (s == 0 || !labelled[0][i]) plane.mark(k, s == 0 ? "done" : "frontier");
    }
    t.set("labels", static_cast<int>(asked[0].size()));
  }

  const std::string every = "the model given every label (" + std::to_string(best) + "%)";
  if (reached[0] > 0 && reached[1] > 0) {
    t.note("Within 2 points of " + every + ": uncertainty sampling after " + std::to_string(reached[0]) +
           " labels, random sampling after " + std::to_string(reached[1]));
  } else if (reached[1] > 0) {
    t.note("Random sampling comes within 2 points of " + every + " after " + std::to_string(reached[1]) +
           " labels; uncertainty sampling never does. Asking only near its own boundary, it never learns what it "
           "does not know");
  } else if (reached[0] > 0) {
    t.note("Uncertainty sampling comes within 2 points of " + every + " after " + std::to_string(reached[0]) +
           " labels; random sampling never does");
  } else {
    t.note("Neither strategy comes within 2 points of " + every + " in " + std::to_string(asked[0].size()) +
           " labels");
  }
}

ALGOVIZ_TOPIC("machine-learning/active-learning", run)

}  // namespace
