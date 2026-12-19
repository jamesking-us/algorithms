// Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.
#include "algoviz/topic.h"

// The length of the closed tour, including the leg from the last city back to the first.
static int tour_length(const AvGraph *g, const int *tour, int n) {
  int total = 0;
  for (int i = 0; i < n; ++i) {
    total += (int)av_graph_weight(g, tour[i], tour[(i + 1) % n]);
  }
  return total;
}

// Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge.
static int *nearest_neighbour(AvGraph *g, AvTracer *t, int start) {
  bool *visited = AV_NEW(bool, av_graph_size(g));
  int *tour = AV_NEW(int, av_graph_size(g));
  int size = 0;
  tour[size++] = start;
  visited[start] = true;
  av_graph_mark_node(g, start, "active");
  av_graph_set_value(g, start, 1);
  int current = start;
  int length = 0;
  while (size < av_graph_size(g)) {
    int nearest = -1;
    for (int k = 0; k < av_graph_degree(g, current); k++) {
      int v = av_graph_neighbor(g, current, k);
      if (!visited[v] && (nearest == -1 || av_graph_weight(g, current, v) < av_graph_weight(g, current, nearest))) {
        nearest = v;
      }
    }
    av_graph_mark_node(g, current, "done");
    av_graph_mark_edge(g, current, nearest, "path");
    visited[nearest] = true;
    tour[size++] = nearest;
    av_graph_set_value(g, nearest, (double)size);
    av_graph_mark_node(g, nearest, "active");
    length += (int)av_graph_weight(g, current, nearest);
    av_set(t, "tour length", av_int(length));
    current = nearest;
  }
  av_graph_mark_node(g, current, "done");
  av_graph_mark_edge(g, current, start, "path");  // every city is visited: go home
  length += (int)av_graph_weight(g, current, start);
  av_set(t, "tour length", av_int(length));
  return tour;
}

// Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps.
static void two_opt(AvGraph *g, AvTracer *t, int *tour, int n) {
  int length = tour_length(g, tour, n);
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
        av_graph_mark_edge(g, a, b, "active");
        av_graph_mark_edge(g, c, d, "active");
        // Replace the legs a-b and c-d by a-c and b-d: is that shorter?
        av_graph_inspect(g, a, c);
        av_graph_inspect(g, b, d);
        int change = (int)(av_graph_weight(g, a, c) + av_graph_weight(g, b, d) - av_graph_weight(g, a, b) -
                           av_graph_weight(g, c, d));
        if (change < 0) {
          av_graph_mark_edge(g, a, b, "idle");
          av_graph_mark_edge(g, c, d, "idle");
          av_graph_mark_edge(g, a, c, "path");
          av_graph_mark_edge(g, b, d, "path");
          for (int x = i + 1, y = j; x < y; x++, y--) {  // the cities from b to c, in reverse
            int swap = tour[x];
            tour[x] = tour[y];
            tour[y] = swap;
          }
          for (int k = i + 1; k <= j; ++k) {
            av_graph_set_value(g, tour[k], k + 1);
          }
          length += change;
          av_set(t, "tour length", av_int(length));
          improved = true;
        } else {
          av_graph_mark_edge(g, a, b, "path");
          av_graph_mark_edge(g, c, d, "path");
        }
      }
    }
  }
}

// Return a tour through every city, starting and ending at start.
static int *plan_tour(AvGraph *g, AvTracer *t, int start) {
  const int n = av_graph_size(g);
  int *tour = nearest_neighbour(g, t, start);
  int greedy = tour_length(g, tour, n);
  av_set(t, "nearest-neighbour length", av_int(greedy));
  av_notef(t, "The nearest-neighbour tour is %d long. Now try every exchange of two legs", greedy);
  two_opt(g, t, tour, n);
  int shorter = greedy - tour_length(g, tour, n);
  if (shorter > 0) {
    av_notef(t, "No exchange helps any more: 2-opt made the tour %d shorter", shorter);
  } else {
    av_note(t, "No exchange helps: the nearest-neighbour tour was already 2-optimal");
  }
  return tour;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "map", av_get(input, "graph"), NULL);
  plan_tour(g, t, (int)av_get_int(input, "start"));
}

ALGOVIZ_TOPIC("graphs/nearest-neighbour-tsp", run);
