// 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An exchange must save more than rounding error. Without this margin two tours of equal length
// could be exchanged for one another for ever.
constexpr double MARGIN = 1e-9;

using Table = std::vector<std::vector<double>>;

// City names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// The square root by Newton's iteration.
//
// A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
// Newton's iteration is written out, with a fixed number of steps, so that all four languages of
// this site compute exactly the same lengths. In your own code, call std::sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 40; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// The straight-line distance between every two of the cities 0..cities-1, worked out once.
Table distances(const TracedPlane& plane, int cities) {
  Table table;
  for (int a = 0; a < cities; a++) {
    std::vector<double> row;
    for (int b = 0; b < cities; b++) {
      const double dx = plane.x(b) - plane.x(a);
      const double dy = plane.y(b) - plane.y(a);
      row.push_back(square_root(dx * dx + dy * dy));
    }
    table.push_back(row);
  }
  return table;
}

// The length of the closed tour: every leg, and the leg from the last city back to the first.
double tour_length(const std::vector<int>& tour, const Table& distance) {
  double total = 0.0;
  for (std::size_t i = 0; i < tour.size(); i++) {
    total += distance[tour[i]][tour[(i + 1) % tour.size()]];
  }
  return total;
}

// The two ends of the leg from a to b, for drawing it.
std::vector<std::pair<double, double>> edge(const TracedPlane& plane, int a, int b) {
  return {{plane.x(a), plane.y(a)}, {plane.x(b), plane.y(b)}};
}

// Where the cities of the tour are, in the order they are visited.
std::vector<std::pair<double, double>> route(const TracedPlane& plane, const std::vector<int>& tour) {
  std::vector<std::pair<double, double>> positions;
  for (int city : tour) positions.emplace_back(plane.x(city), plane.y(city));
  return positions;
}

// Add the tour's length after this many exchanges to the chart.
void record(TracedPlot& chart, Tracer& t, int exchanges, double length) {
  chart.add("length", exchanges, length);
  t.set("tour length", length);
}

// Shorten the tour in place until no exchange of two edges shortens it further.
void two_opt(TracedPlane& plane, TracedPlot& chart, Tracer& t, std::vector<int>& tour, const Table& distance) {
  const int n = static_cast<int>(tour.size());
  int exchanges = 0;
  record(chart, t, exchanges, tour_length(tour, distance));
  int sweep = 0;
  bool improved = true;
  while (improved) {
    improved = false;
    sweep++;
    t.set("sweep", sweep);
    for (int i = 0; i < n - 2; i++) {
      plane.path("first edge", edge(plane, tour[i], tour[i + 1]), false, "active");
      for (int j = i + 2; j < n; j++) {
        if (i == 0 && j == n - 1) continue;  // these two edges meet at the first city: there is nothing to exchange
        const int a = tour[i];
        const int b = tour[i + 1];
        const int c = tour[j];
        const int d = tour[(j + 1) % n];
        plane.path("second edge", edge(plane, c, d), false, "active");
        // Replace the edges a-b and c-d by a-c and b-d: is that shorter?
        const double saving = distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d]);
        if (saving > MARGIN) {
          // The exchange reverses the part of the tour from b to c.
          std::reverse(tour.begin() + i + 1, tour.begin() + j + 1);
          improved = true;
          exchanges++;
          plane.path("tour", route(plane, tour), true);
          plane.path("first edge", edge(plane, a, c), false, "active");
          plane.path("second edge", edge(plane, b, d), false, "active");
          record(chart, t, exchanges, tour_length(tour, distance));
        }
      }
    }
  }
  t.note("A whole sweep found no exchange that shortens the tour: it is 2-optimal");
  plane.path("first edge", {});
  plane.path("second edge", {});
  plane.path("tour", route(plane, tour), true, "done");
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> tour;  // in the order given
  for (const Json& city : input["cities"].as_array()) {
    const std::string label = name(static_cast<int>(tour.size()));
    tour.push_back(plane.add(city[0].as_double(), city[1].as_double(), label));
  }
  plane.path("tour", route(plane, tour), true);
  TracedPlot chart = t.plot("tour length", {"length"}, "exchanges", "length");
  two_opt(plane, chart, t, tour, distances(plane, static_cast<int>(tour.size())));
}

ALGOVIZ_TOPIC("optimization/two-opt", run);

}  // namespace
