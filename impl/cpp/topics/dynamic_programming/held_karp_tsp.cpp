// Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// How many cities are in a subset. Bit k of a subset is set when city k is in it.
int count_cities(int subset) {
  int count = 0;
  while (subset > 0) {
    count += subset & 1;
    subset >>= 1;
  }
  return count;
}

// The length of the road from city u to city v.
int road(const TracedGraph& g, int u, int v) { return static_cast<int>(g.weight(u, v)); }

// A short name for a set of cities: their labels run together.
//
// A set of more than three cities is named by the cities it leaves out, after a minus
// sign, or is called "all" if it leaves out none: longer names would not fit over a column.
std::string set_label(const TracedGraph& g, int subset) {
  std::string inside;
  std::string outside;
  for (int city = 1; city < g.size(); city++) {
    if (subset & (1 << city)) {
      inside += g.label(city);
    } else {
      outside += g.label(city);
    }
  }
  if (count_cities(subset) <= 3) return inside;
  return outside.empty() ? "all" : "-" + outside;
}

// Return the length of a shortest tour that starts and ends at city 0, and the tour itself.
//
// Every pair of cities must be joined by a road, and there must be at least two cities.
std::pair<int, std::vector<int>> held_karp(TracedGraph& g, Tracer& t) {
  const int n = g.size();
  // Every non-empty set of cities that leaves out the start, smallest sets first.
  std::vector<int> subsets;
  std::vector<int> column_of(1 << n, 0);
  for (int size = 1; size < n; size++) {
    for (int subset = 2; subset < (1 << n); subset += 2) {
      if (count_cities(subset) == size) {
        column_of[subset] = static_cast<int>(subsets.size());
        subsets.push_back(subset);
      }
    }
  }

  // The cell for city j and set S holds the length of the shortest path that starts at
  // city 0, visits every city of S and no other, and ends at j, which is in S.
  // City j has row j - 1; the sets are the columns.
  std::vector<std::string> row_labels;
  for (int city = 1; city < n; city++) row_labels.push_back(g.label(city));
  std::vector<std::string> col_labels;
  for (int subset : subsets) col_labels.push_back(set_label(g, subset));
  TracedGrid cost = t.table("cost", row_labels, col_labels);

  bool quiet = false;  // with six cities or more, the candidates for the larger sets are not shown
  for (int subset : subsets) {
    if (n > 5 && count_cities(subset) == 3 && !quiet) {
      quiet = true;
      t.note("Larger sets are filled in the same way. From here on only the result in each cell is shown");
    }
    for (int last = 1; last < n; last++) {
      if (!(subset & (1 << last))) continue;
      const int rest = subset ^ (1 << last);  // the cities visited before the last one
      if (rest == 0) {
        g.inspect(0, last);
        cost.set(last - 1, column_of[subset], road(g, 0, last));  // straight from the start
        continue;
      }
      if (quiet) t.pause();
      int shortest = -1;
      for (int before = 1; before < n; before++) {
        if (rest & (1 << before)) {
          const int so_far = cost.get(before - 1, column_of[rest]);
          g.inspect(before, last);
          const int candidate = so_far + road(g, before, last);
          if (shortest < 0 || candidate < shortest) shortest = candidate;
        }
      }
      t.resume();
      cost.set(last - 1, column_of[subset], shortest);
    }
  }

  // Close the tour: from the last city of a path through all of them, go back to the start.
  const int everything = subsets.back();
  int best_length = -1;
  int best_last = 0;
  for (int last = 1; last < n; last++) {
    const int so_far = cost.get(last - 1, column_of[everything]);
    g.inspect(last, 0);
    const int candidate = so_far + road(g, last, 0);
    if (best_length < 0 || candidate < best_length) {
      best_length = candidate;
      best_last = last;
    }
  }
  t.set("tour length", best_length);

  // Walk back through the table. Each cell on the way was built from one cell of the set
  // without its last city: the first one that gives exactly the cell's value.
  std::vector<int> tour(n + 1, 0);
  g.mark_edge(best_last, 0, "path");
  int subset = everything;
  int last = best_last;
  for (int position = n - 1; position > 0; position--) {
    tour[position] = last;
    cost.mark(last - 1, column_of[subset], "path");
    const int rest = subset ^ (1 << last);
    int previous = 0;  // the start, unless a city of the rest leads here
    for (int before = 1; before < n; before++) {
      if (rest & (1 << before)) {
        const int through = cost.value(before - 1, column_of[rest]) + road(g, before, last);
        if (through == cost.value(last - 1, column_of[subset])) {
          previous = before;
          break;
        }
      }
    }
    g.mark_edge(previous, last, "path");
    subset = rest;
    last = previous;
  }

  TracedList order = t.list("tour", "cities");
  for (int city : tour) order.append(city);
  return {best_length, tour};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("cities", input["graph"]);
  held_karp(g, t);
}

ALGOVIZ_TOPIC("dynamic-programming/held-karp-tsp", run)

}  // namespace
