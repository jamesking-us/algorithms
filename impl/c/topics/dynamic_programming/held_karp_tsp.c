// Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.
#include "algoviz/topic.h"

// How many cities are in a subset. Bit k of a subset is set when city k is in it.
static int count_cities(int subset) {
  int count = 0;
  while (subset > 0) {
    count += subset & 1;
    subset >>= 1;
  }
  return count;
}

// The length of the road from city u to city v.
static int road(const AvGraph *g, int u, int v) { return (int)av_graph_weight(g, u, v); }

// A short name for a set of cities: their labels run together.
//
// A set of more than three cities is named by the cities it leaves out, after a minus
// sign, or is called "all" if it leaves out none: longer names would not fit over a column.
static const char *set_label(const AvGraph *g, int subset) {
  const char *inside = "";
  const char *outside = "";
  for (int city = 1; city < av_graph_size(g); city++) {
    if (subset & (1 << city)) {
      inside = av_format("%s%s", inside, av_graph_label(g, city));
    } else {
      outside = av_format("%s%s", outside, av_graph_label(g, city));
    }
  }
  if (count_cities(subset) <= 3) return inside;
  return outside[0] == '\0' ? "all" : av_format("-%s", outside);
}

// Return the length of a shortest tour that starts and ends at city 0, and write the tour to *tour_out.
//
// Every pair of cities must be joined by a road, and there must be at least two cities.
static int held_karp(AvGraph *g, AvTracer *t, int **tour_out) {
  const int n = av_graph_size(g);
  // Every non-empty set of cities that leaves out the start, smallest sets first.
  AvInts subsets = {0};
  int *column_of = AV_NEW(int, 1 << n);
  for (int size = 1; size < n; size++) {
    for (int subset = 2; subset < (1 << n); subset += 2) {
      if (count_cities(subset) == size) {
        column_of[subset] = subsets.len;
        av_push(&subsets, subset);
      }
    }
  }

  // The cell for city j and set S holds the length of the shortest path that starts at
  // city 0, visits every city of S and no other, and ends at j, which is in S.
  // City j has row j - 1; the sets are the columns.
  const char **row_labels = AV_NEW(const char *, n - 1);
  for (int city = 1; city < n; city++) row_labels[city - 1] = av_graph_label(g, city);
  const char **col_labels = AV_NEW(const char *, subsets.len);
  for (int k = 0; k < subsets.len; k++) col_labels[k] = set_label(g, subsets.items[k]);
  AvGrid *cost = av_table(t, "cost", row_labels, n - 1, col_labels, subsets.len);

  bool quiet = false;  // with six cities or more, the candidates for the larger sets are not shown
  for (int k = 0; k < subsets.len; k++) {
    const int subset = subsets.items[k];
    if (n > 5 && count_cities(subset) == 3 && !quiet) {
      quiet = true;
      av_note(t, "Larger sets are filled in the same way. From here on only the result in each cell is shown");
    }
    for (int last = 1; last < n; last++) {
      if (!(subset & (1 << last))) continue;
      const int rest = subset ^ (1 << last);  // the cities visited before the last one
      if (rest == 0) {
        av_graph_inspect(g, 0, last);
        av_grid_set(cost, last - 1, column_of[subset], road(g, 0, last));  // straight from the start
        continue;
      }
      if (quiet) av_pause(t);
      int shortest = -1;
      for (int before = 1; before < n; before++) {
        if (rest & (1 << before)) {
          const int so_far = av_grid_get(cost, before - 1, column_of[rest]);
          av_graph_inspect(g, before, last);
          const int candidate = so_far + road(g, before, last);
          if (shortest < 0 || candidate < shortest) shortest = candidate;
        }
      }
      av_resume(t);
      av_grid_set(cost, last - 1, column_of[subset], shortest);
    }
  }

  // Close the tour: from the last city of a path through all of them, go back to the start.
  const int everything = av_last(&subsets);
  int best_length = -1;
  int best_last = 0;
  for (int last = 1; last < n; last++) {
    const int so_far = av_grid_get(cost, last - 1, column_of[everything]);
    av_graph_inspect(g, last, 0);
    const int candidate = so_far + road(g, last, 0);
    if (best_length < 0 || candidate < best_length) {
      best_length = candidate;
      best_last = last;
    }
  }
  av_set(t, "tour length", av_int(best_length));

  // Walk back through the table. Each cell on the way was built from one cell of the set
  // without its last city: the first one that gives exactly the cell's value.
  int *tour = AV_NEW(int, n + 1);
  av_graph_mark_edge(g, best_last, 0, "path");
  int subset = everything;
  int last = best_last;
  for (int position = n - 1; position > 0; position--) {
    tour[position] = last;
    av_grid_mark(cost, last - 1, column_of[subset], "path");
    const int rest = subset ^ (1 << last);
    int previous = 0;  // the start, unless a city of the rest leads here
    for (int before = 1; before < n; before++) {
      if (rest & (1 << before)) {
        const int through = av_grid_value(cost, before - 1, column_of[rest]) + road(g, before, last);
        if (through == av_grid_value(cost, last - 1, column_of[subset])) {
          previous = before;
          break;
        }
      }
    }
    av_graph_mark_edge(g, previous, last, "path");
    subset = rest;
    last = previous;
  }

  AvList *order = av_list(t, "tour", "cities");
  for (int k = 0; k <= n; k++) av_list_append(order, tour[k]);
  *tour_out = tour;
  return best_length;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "cities", av_get(input, "graph"), NULL);
  int *tour;
  held_karp(g, t, &tour);
}

ALGOVIZ_TOPIC("dynamic-programming/held-karp-tsp", run);
