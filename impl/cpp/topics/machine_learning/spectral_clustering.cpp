// Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//
// Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
// one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
// (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
// smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
// linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
// iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
// direction that grows fastest once the constant direction is taken out at every step.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Point = std::pair<double, double>;
using Link = std::pair<int, int>;

// Edges (i, j), i < j, wherever j is among the k nearest points of i or i among those of j.
// Ties in distance go to the point that comes first.
std::vector<Link> nearest_neighbour_edges(const std::vector<Point>& points, int k) {
  const std::size_t n = points.size();
  std::vector<std::vector<bool>> linked(n, std::vector<bool>(n, false));
  for (std::size_t i = 0; i < n; i++) {
    std::vector<std::pair<double, int>> order;
    for (std::size_t j = 0; j < n; j++) {
      if (j != i) {
        const double dx = points[i].first - points[j].first;
        const double dy = points[i].second - points[j].second;
        order.emplace_back(dx * dx + dy * dy, static_cast<int>(j));
      }
    }
    std::sort(order.begin(), order.end());
    const std::size_t take = std::min(order.size(), static_cast<std::size_t>(k));
    for (std::size_t m = 0; m < take; m++) {
      const std::size_t j = static_cast<std::size_t>(order[m].second);
      linked[i][j] = true;
      linked[j][i] = true;
    }
  }
  std::vector<Link> edges;
  for (std::size_t i = 0; i < n; i++) {
    for (std::size_t j = i + 1; j < n; j++) {
      if (linked[i][j]) edges.emplace_back(static_cast<int>(i), static_cast<int>(j));
    }
  }
  return edges;
}

// Take out the constant direction (subtract the mean) and scale to length 1.
void deflate_and_normalise(std::vector<double>& v) {
  double mean = 0.0;
  for (double x : v) mean += x;
  mean /= static_cast<double>(v.size());
  double length = 0.0;
  for (double& x : v) {
    x -= mean;
    length += x * x;
  }
  length = std::sqrt(length);
  if (length > 0.0) {
    for (double& x : v) x /= length;
  }
}

// v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes.
double rayleigh(const std::vector<double>& v, const std::vector<Link>& edges) {
  double total = 0.0;
  for (const auto& [i, j] : edges) {
    const double d = v[static_cast<std::size_t>(i)] - v[static_cast<std::size_t>(j)];
    total += d * d;
  }
  return total;
}

void show(TracedGraph& graph, TracedPlot& chart, Tracer& t, const std::vector<double>& v, const std::vector<Link>& edges,
          int iteration) {
  t.set("iteration", iteration);
  for (std::size_t i = 0; i < v.size(); i++) graph.set_value(static_cast<int>(i), v[i]);
  const double estimate = rayleigh(v, edges);
  t.set("v . L v", estimate);
  chart.add("v . L v", iteration, estimate);
}

// Power iteration with c I - L, keeping the vector at right angles to the constant vector.
//
// The first `shown` multiplications are shown, then one in `every`, and the last.
std::vector<double> fiedler_vector(TracedGraph& graph, TracedPlot& chart, Tracer& t, std::uint64_t seed,
                                   int max_iterations, int shown, int every, double tolerance) {
  const std::size_t n = static_cast<std::size_t>(graph.size());
  std::vector<Link> edges;
  for (const Edge& e : graph.edges()) edges.emplace_back(e.u, e.v);
  std::vector<std::vector<std::size_t>> neighbours(n);
  for (const auto& [u, v] : edges) {
    neighbours[static_cast<std::size_t>(u)].push_back(static_cast<std::size_t>(v));
    neighbours[static_cast<std::size_t>(v)].push_back(static_cast<std::size_t>(u));
  }
  double shift = 0.0;  // c = twice the largest degree: no eigenvalue of L is larger
  for (std::size_t i = 0; i < n; i++) shift = std::max(shift, 2.0 * static_cast<double>(neighbours[i].size()));
  t.set("c", shift);
  Prng prng(seed);
  std::vector<double> v(n, 0.0);
  for (std::size_t i = 0; i < n; i++) v[i] = 2.0 * prng.next_double() - 1.0;
  deflate_and_normalise(v);
  show(graph, chart, t, v, edges, 0);
  int iteration = 0;
  while (iteration < max_iterations) {
    iteration++;
    std::vector<double> w(n, 0.0);
    for (std::size_t i = 0; i < n; i++) {
      double total = (shift - static_cast<double>(neighbours[i].size())) * v[i];  // (c I - L) v, one row at a time
      for (std::size_t j : neighbours[i]) total += v[j];
      w[i] = total;
    }
    deflate_and_normalise(w);
    double change = 0.0;
    for (std::size_t i = 0; i < n; i++) change += (w[i] - v[i]) * (w[i] - v[i]);
    v = w;
    const bool settled = change < tolerance * tolerance;
    if (iteration <= shown || iteration % every == 0 || settled || iteration == max_iterations) {
      show(graph, chart, t, v, edges, iteration);
    }
    if (settled) break;
    if (iteration == shown && shown < max_iterations) {
      t.note("Skipping ahead: showing one multiplication in " + std::to_string(every));
    }
  }
  return v;
}

// Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut.
std::vector<int> split(TracedGraph& graph, Tracer& t, const std::vector<double>& v) {
  std::vector<int> side;
  for (double x : v) side.push_back(x >= 0.0 ? 0 : 1);
  for (std::size_t i = 0; i < v.size(); i++) graph.mark_node(static_cast<int>(i), side[i] == 0 ? "visited" : "done");
  int cut = 0;
  for (const Edge& e : graph.edges()) {
    if (side[static_cast<std::size_t>(e.u)] != side[static_cast<std::size_t>(e.v)]) {
      graph.mark_edge(e.u, e.v, "rejected");
      cut++;
    }
  }
  t.set("edges cut", cut);
  return side;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Cluster 1");
  t.legend("done", "Cluster 2");
  t.legend("rejected", "Cut");
  const Json& box = input["plane"];
  std::vector<Point> points;
  for (const Json& item : input["points"].as_array()) points.emplace_back(item[0].as_double(), item[1].as_double());
  const std::vector<Link> edges = nearest_neighbour_edges(points, static_cast<int>(input["k"].as_int()));
  const double width = box["x_max"].as_double() - box["x_min"].as_double();
  const double height = box["y_max"].as_double() - box["y_min"].as_double();
  Json::Array nodes;
  for (std::size_t i = 0; i < points.size(); i++) {
    nodes.push_back(Json(Json::Object{{"label", std::string(1, static_cast<char>('A' + i))},
                                      {"x", (points[i].first - box["x_min"].as_double()) / width},
                                      {"y", (box["y_max"].as_double() - points[i].second) / height}}));
  }
  Json::Array links;
  for (const auto& [u, v] : edges) links.push_back(Json(Json::Array{u, v}));
  TracedGraph graph = t.graph("neighbours", Json(Json::Object{{"directed", false}, {"nodes", Json(std::move(nodes))},
                                                              {"edges", Json(std::move(links))}}));
  TracedPlot chart = t.plot("cut size", {"v . L v"}, "iteration", "v . L v");
  const std::vector<double> v =
      fiedler_vector(graph, chart, t, static_cast<std::uint64_t>(input["seed"].as_int()),
                     static_cast<int>(input["max_iterations"].as_int()), static_cast<int>(input["shown"].as_int()),
                     static_cast<int>(input["every"].as_int()), input["tolerance"].as_double());
  split(graph, t, v);
}

ALGOVIZ_TOPIC("machine-learning/spectral-clustering", run)

}  // namespace
