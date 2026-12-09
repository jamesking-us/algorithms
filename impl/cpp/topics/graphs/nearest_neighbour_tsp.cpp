// Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The length of the closed tour, including the leg from the last city back to the first.
int tour_length(const TracedGraph& g, const std::vector<int>& tour) {
  int total = 0;
  for (std::size_t i = 0; i < tour.size(); ++i) {
    total += static_cast<int>(g.weight(tour[i], tour[(i + 1) % tour.size()]));
  }
  return total;
}

// Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge.
std::vector<int> nearest_neighbour(TracedGraph& g, Tracer& t, int start) {
  std::vector<bool> visited(g.size(), false);
  std::vector<int> tour{start};
  visited[start] = true;
  g.mark_node(start, "active");
  g.set_value(start, 1);
  int current = start;
  int length = 0;
  while (static_cast<int>(tour.size()) < g.size()) {
    int nearest = -1;
    for (int v : g.neighbors(current)) {
      if (!visited[v] && (nearest == -1 || g.weight(current, v) < g.weight(current, nearest))) {
        nearest = v;
      }
    }
    g.mark_node(current, "done");
    g.mark_edge(current, nearest, "path");
    visited[nearest] = true;
    tour.push_back(nearest);
    g.set_value(nearest, static_cast<double>(tour.size()));
    g.mark_node(nearest, "active");
    length += static_cast<int>(g.weight(current, nearest));
    t.set("tour length", length);
    current = nearest;
  }
  g.mark_node(current, "done");
  g.mark_edge(current, start, "path");  // every city is visited: go home
  length += static_cast<int>(g.weight(current, start));
  t.set("tour length", length);
  return tour;
}

// Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps.
void two_opt(TracedGraph& g, Tracer& t, std::vector<int>& tour) {
  const int n = static_cast<int>(tour.size());
  int length = tour_length(g, tour);
  bool improved = true;
  while (improved) {
    improved = false;
    for (int i = 0; i < n - 2; ++i) {
      for (int j = i + 2; j < n; ++j) {
        if (i == 0 && j == n - 1) {
          continue;  // these two legs meet at the first city: there is nothing to exchange
        }
        int a = tour[i], b = tour[i + 1];
        int c = tour[j], d = tour[(j + 1) % n];
        g.mark_edge(a, b, "active");
        g.mark_edge(c, d, "active");
        // Replace the legs a-b and c-d by a-c and b-d: is that shorter?
        g.inspect(a, c);
        g.inspect(b, d);
        int change = static_cast<int>(g.weight(a, c) + g.weight(b, d) - g.weight(a, b) - g.weight(c, d));
        if (change < 0) {
          g.mark_edge(a, b, "idle");
          g.mark_edge(c, d, "idle");
          g.mark_edge(a, c, "path");
          g.mark_edge(b, d, "path");
          std::reverse(tour.begin() + i + 1, tour.begin() + j + 1);  // the cities from b to c, in reverse
          for (int k = i + 1; k <= j; ++k) {
            g.set_value(tour[k], k + 1);
          }
          length += change;
          t.set("tour length", length);
          improved = true;
        } else {
          g.mark_edge(a, b, "path");
          g.mark_edge(c, d, "path");
        }
      }
    }
  }
}

// Return a tour through every city, starting and ending at start.
std::vector<int> plan_tour(TracedGraph& g, Tracer& t, int start) {
  std::vector<int> tour = nearest_neighbour(g, t, start);
  int greedy = tour_length(g, tour);
  t.set("nearest-neighbour length", greedy);
  t.note("The nearest-neighbour tour is " + std::to_string(greedy) + " long. Now try every exchange of two legs");
  two_opt(g, t, tour);
  int shorter = greedy - tour_length(g, tour);
  if (shorter > 0) {
    t.note("No exchange helps any more: 2-opt made the tour " + std::to_string(shorter) + " shorter");
  } else {
    t.note("No exchange helps: the nearest-neighbour tour was already 2-optimal");
  }
  return tour;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("map", input["graph"]);
  plan_tour(g, t, static_cast<int>(input["start"].as_int()));
}

ALGOVIZ_TOPIC("graphs/nearest-neighbour-tsp", run)

}  // namespace
