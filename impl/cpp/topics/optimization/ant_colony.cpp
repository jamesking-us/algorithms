// Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Matrix = std::vector<std::vector<double>>;

// The straight-line distance between every pair of cities.
Matrix road_lengths(const std::vector<double>& xs, const std::vector<double>& ys) {
  const int n = static_cast<int>(xs.size());
  Matrix length(n, std::vector<double>(n, 0.0));
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      const double dx = xs[i] - xs[j];
      const double dy = ys[i] - ys[j];
      length[i][j] = std::sqrt(dx * dx + dy * dy);
    }
  }
  return length;
}

// The base multiplied by itself `exponent` times. The exponents here are small whole numbers.
double power(double base, int exponent) {
  double result = 1.0;
  for (int k = 0; k < exponent; k++) result *= base;
  return result;
}

// The length of a round trip through the cities in the order given.
double tour_length(const Matrix& length, const std::vector<int>& tour) {
  const int n = static_cast<int>(tour.size());
  double total = 0.0;
  for (int k = 0; k < n; k++) total += length[tour[k]][tour[(k + 1) % n]];
  return total;
}

// The positions of a tour's cities, in the order it visits them.
std::vector<std::pair<double, double>> route(const std::vector<double>& xs, const std::vector<double>& ys,
                                             const std::vector<int>& tour) {
  std::vector<std::pair<double, double>> positions;
  for (int city : tour) positions.emplace_back(xs[city], ys[city]);
  return positions;
}

// One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal.
std::vector<int> build_tour(TracedPlane& plane, const std::vector<int>& cities, const Matrix& length,
                            const Matrix& pheromone, int alpha, int beta, Prng& prng) {
  const int n = static_cast<int>(cities.size());
  int current = prng.next_int(n);
  std::vector<bool> visited(n, false);
  visited[current] = true;
  std::vector<int> tour{current};
  plane.mark(cities[current], "active");
  plane.path("ant tour", {{plane.x(cities[current]), plane.y(cities[current])}}, false, "frontier");

  while (static_cast<int>(tour.size()) < n) {
    // The appeal of a road is the strength of its trail to the power alpha
    // times its nearness (one over its length) to the power beta.
    std::vector<double> appeal(n, 0.0);
    double total = 0.0;
    for (int city = 0; city < n; city++) {
      if (!visited[city]) {
        const double trail = power(pheromone[current][city], alpha);
        const double nearness = power(1.0 / length[current][city], beta);
        appeal[city] = trail * nearness;
        total += appeal[city];
      }
    }

    // Spin a wheel on which every city still to visit has a slice as wide as its appeal.
    double spin = prng.next_double() * total;
    int chosen = -1;
    for (int city = 0; city < n; city++) {
      if (!visited[city]) {
        chosen = city;
        spin -= appeal[city];
        if (spin < 0.0) break;
      }
    }

    visited[chosen] = true;
    tour.push_back(chosen);
    current = chosen;
    plane.mark(cities[current], "active");
    plane.extend("ant tour", plane.x(cities[current]), plane.y(cities[current]));
  }

  plane.mark_all(cities, "idle");
  return tour;
}

// For the picture only: the strongest trail that passes near a position, fading away from its road.
double trail_near(const std::vector<double>& xs, const std::vector<double>& ys, const Matrix& pheromone, double x,
                  double y) {
  const double reach = 0.045;  // how far from a road its trail is still drawn
  double strongest = 0.0;
  const int n = static_cast<int>(xs.size());
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      // How far along the road from i to j is the place on it nearest to (x, y)?
      const double road_x = xs[j] - xs[i];
      const double road_y = ys[j] - ys[i];
      double along = ((x - xs[i]) * road_x + (y - ys[i]) * road_y) / (road_x * road_x + road_y * road_y);
      if (along < 0.0) along = 0.0;
      if (along > 1.0) along = 1.0;
      const double dx = x - (xs[i] + along * road_x);
      const double dy = y - (ys[i] + along * road_y);
      const double shown = pheromone[i][j] * (1.0 - (dx * dx + dy * dy) / (reach * reach));
      if (shown > strongest) strongest = shown;
    }
  }
  return std::floor(strongest * 100.0) / 100.0;  // hundredths are plenty for a picture
}

// Return the shortest tour any ant found, and its length. The cities must all be in different places.
std::pair<std::vector<int>, double> ant_colony(TracedPlane& plane, TracedPlot& chart, Tracer& t,
                                               const std::vector<int>& cities, int ants, int iterations, int alpha,
                                               int beta, double evaporation, double deposit, Prng& prng) {
  const int n = static_cast<int>(cities.size());
  std::vector<double> xs;
  std::vector<double> ys;
  for (int city : cities) {
    xs.push_back(plane.x(city));
    ys.push_back(plane.y(city));
  }
  const Matrix length = road_lengths(xs, ys);
  Matrix pheromone(n, std::vector<double>(n, 1.0));  // every road starts with the same trail
  plane.set_field(49, 49, [&](double x, double y) { return trail_near(xs, ys, pheromone, x, y); });
  std::vector<int> best_tour;
  double best_length = 0.0;

  for (int iteration = 1; iteration <= iterations; iteration++) {
    t.set("iteration", iteration);
    std::vector<std::vector<int>> tours;
    std::vector<double> lengths;
    double total = 0.0;
    for (int ant = 0; ant < ants; ant++) {
      if (iteration > 1) t.pause();  // after the first iteration only the finished tour is shown
      const std::vector<int> tour = build_tour(plane, cities, length, pheromone, alpha, beta, prng);
      t.resume();
      const double travelled = tour_length(length, tour);
      plane.path("ant tour", route(xs, ys, tour), true, "frontier");
      t.set("tour length", travelled);
      if (best_tour.empty() || travelled < best_length) {
        best_tour = tour;
        best_length = travelled;
        plane.path("best tour", route(xs, ys, tour), true, "path");
        t.set("best length", best_length);
      }
      tours.push_back(tour);
      lengths.push_back(travelled);
      total += travelled;
    }

    // Every trail fades a little, then each ant strengthens the roads of its own tour:
    // the shorter the tour, the more it lays down.
    const double kept = 1.0 - evaporation;
    for (int i = 0; i < n; i++) {
      for (int j = 0; j < n; j++) pheromone[i][j] *= kept;
    }
    for (int ant = 0; ant < ants; ant++) {
      for (int k = 0; k < n; k++) {
        const int a = tours[ant][k];
        const int b = tours[ant][(k + 1) % n];
        pheromone[a][b] += deposit / lengths[ant];
        pheromone[b][a] = pheromone[a][b];
      }
    }
    plane.set_field(49, 49, [&](double x, double y) { return trail_near(xs, ys, pheromone, x, y); });
    chart.add("best", iteration, best_length);
    chart.add("mean", iteration, total / static_cast<double>(ants));
    if (iteration == 1 && iterations > 1) {
      t.note("That iteration showed every choice. From here on each ant's finished tour is drawn in one step");
    }
  }

  plane.path("ant tour", {});
  return {best_tour, best_length};
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("map", input["plane"]);
  std::vector<int> cities;
  for (const Json& city : input["cities"].as_array()) {
    cities.push_back(plane.add(city["x"].as_double(), city["y"].as_double(), city["label"].as_string()));
  }
  TracedPlot chart = t.plot("length", {"best", "mean"}, "iteration", "tour length");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  ant_colony(plane, chart, t, cities, static_cast<int>(input["ants"].as_int()),
             static_cast<int>(input["iterations"].as_int()), static_cast<int>(input["alpha"].as_int()),
             static_cast<int>(input["beta"].as_int()), input["evaporation"].as_double(),
             input["deposit"].as_double(), prng);
}

ALGOVIZ_TOPIC("optimization/ant-colony", run)

}  // namespace
