// Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.
#include "algoviz/topic.h"

typedef struct {
  int first;
  int second;
} Pair;

// For every edge still present, the number of shortest paths between pairs of nodes that cross it.
//
// A pair joined by several shortest paths shares its one unit equally among them. This is Brandes'
// method: one breadth-first search per source, then a pass back from the farthest nodes.
static double *edge_betweenness(int n, const Pair *ends, int m, const bool *present) {
  typedef AV_VEC(Pair) Pairs;
  Pairs *adjacent = AV_NEW(Pairs, n);  // (neighbour, edge number)
  for (int k = 0; k < m; ++k) {
    if (present[k]) {
      av_push(&adjacent[ends[k].first], (Pair){ends[k].second, k});
      av_push(&adjacent[ends[k].second], (Pair){ends[k].first, k});
    }
  }
  double *score = AV_NEW(double, m);
  int *distance = AV_NEW(int, n);
  long long *paths = AV_NEW(long long, n);
  Pairs *before = AV_NEW(Pairs, n);
  double *dependency = AV_NEW(double, n);
  AvInts order = {0};
  AvInts queue = {0};
  for (int s = 0; s < n; ++s) {
    for (int v = 0; v < n; v++) {
      distance[v] = -1;
      paths[v] = 0;
      before[v].len = 0;
      dependency[v] = 0.0;
    }
    order.len = 0;
    distance[s] = 0;
    paths[s] = 1;
    queue.len = 0;
    av_push(&queue, s);
    for (int head = 0; head < queue.len; ++head) {
      int v = queue.items[head];
      av_push(&order, v);
      for (int i = 0; i < adjacent[v].len; i++) {
        int w = adjacent[v].items[i].first;
        int k = adjacent[v].items[i].second;
        if (distance[w] < 0) {
          distance[w] = distance[v] + 1;
          av_push(&queue, w);
        }
        if (distance[w] == distance[v] + 1) {
          paths[w] += paths[v];
          av_push(&before[w], (Pair){v, k});
        }
      }
    }
    for (int j = order.len - 1; j >= 0; j--) {
      int w = order.items[j];
      for (int i = 0; i < before[w].len; i++) {
        int v = before[w].items[i].first;
        int k = before[w].items[i].second;
        double share = (double)paths[v] / (double)paths[w] * (1.0 + dependency[w]);
        score[k] += share;
        dependency[v] += share;
      }
    }
  }
  for (int k = 0; k < m; k++) {
    score[k] /= 2;  // every pair was counted from both ends
  }
  return score;
}

// Number the connected components 0, 1, 2, ... in order of their smallest node.
static int *communities(int n, const Pair *ends, int m, const bool *present) {
  AvInts *adjacent = AV_NEW(AvInts, n);
  for (int k = 0; k < m; ++k) {
    if (present[k]) {
      av_push(&adjacent[ends[k].first], ends[k].second);
      av_push(&adjacent[ends[k].second], ends[k].first);
    }
  }
  int *group = AV_NEW(int, n);
  for (int v = 0; v < n; v++) group[v] = -1;
  int count = 0;
  AvInts queue = {0};
  for (int s = 0; s < n; ++s) {
    if (group[s] != -1) {
      continue;
    }
    group[s] = count;
    queue.len = 0;
    av_push(&queue, s);
    for (int head = 0; head < queue.len; ++head) {
      const AvInts around = adjacent[queue.items[head]];
      for (int i = 0; i < around.len; i++) {
        int w = around.items[i];
        if (group[w] == -1) {
          group[w] = count;
          av_push(&queue, w);
        }
      }
    }
    count += 1;
  }
  return group;
}

// How much more the communities hold of the original edges than random wiring with the same degrees would.
//
// Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
// the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
static double modularity(int n, const Pair *ends, int count, const int *group) {
  const long long m = count;
  if (m == 0) {
    return 0.0;
  }
  long long *inside = AV_NEW(long long, n);
  long long *degree = AV_NEW(long long, n);
  for (int k = 0; k < count; k++) {
    int u = ends[k].first;
    int v = ends[k].second;
    degree[group[u]] += 1;
    degree[group[v]] += 1;
    if (group[u] == group[v]) {
      inside[group[u]] += 1;
    }
  }
  long long numerator = 0;
  for (int c = 0; c < n; ++c) {
    numerator += 4 * m * inside[c] - degree[c] * degree[c];
  }
  return (double)numerator / (double)(4 * m * m);
}

// Write each node's community number beside it, where it changed.
static void show(AvGraph *g, AvTracer *t, int *shown, const int *group) {
  int most = group[0];
  for (int x = 0; x < av_graph_size(g); ++x) {
    if (shown[x] != group[x]) {
      shown[x] = group[x];
      av_graph_set_value(g, x, group[x]);
    }
    if (group[x] > most) most = group[x];
  }
  av_set(t, "communities", av_int(most + 1));
}

static bool same_groups(const int *a, const int *b, int n) {
  for (int v = 0; v < n; v++) {
    if (a[v] != b[v]) return false;
  }
  return true;
}

// Remove every edge in turn and return the split into communities with the highest modularity, and set that modularity.
static int *girvan_newman(AvGraph *g, AvPlot *chart, AvTracer *t, double *best_out) {
  const int n = av_graph_size(g);
  const int m = av_graph_edge_count(g);
  Pair *ends = AV_NEW(Pair, m);
  for (int k = 0; k < m; k++) {
    AvEdge e = av_graph_edge(g, k);
    ends[k] = (Pair){e.u, e.v};
  }
  bool *present = AV_NEW(bool, m);
  for (int k = 0; k < m; k++) present[k] = true;
  int *shown = AV_NEW(int, n);
  for (int v = 0; v < n; v++) shown[v] = -1;
  int *group = communities(n, ends, m, present);
  show(g, t, shown, group);
  double q = modularity(n, ends, m, group);
  av_set(t, "modularity", av_real(q));
  av_plot_add(chart, "modularity", 0, q);
  double best = q;
  int *best_group = group;

  for (int step = 1; step <= m; ++step) {
    double *score = edge_betweenness(n, ends, m, present);
    int cut = -1;
    for (int k = 0; k < m; ++k) {
      if (present[k]) {
        int u = ends[k].first;
        int v = ends[k].second;
        if (score[k] != av_graph_weight(g, u, v)) {
          av_graph_set_weight(g, u, v, score[k]);
        }
        if (cut == -1 || score[k] > score[cut] + 1e-9) {
          cut = k;  // the first edge with the highest score
        }
      }
    }
    int u = ends[cut].first;
    int v = ends[cut].second;
    av_graph_mark_edge(g, u, v, "active");
    present[cut] = false;
    av_graph_mark_edge(g, u, v, "rejected");

    int *split = communities(n, ends, m, present);
    if (!same_groups(split, group, n)) {
      group = split;
      show(g, t, shown, group);
      q = modularity(n, ends, m, group);
      av_set(t, "modularity", av_real(q));
      if (q > best + 1e-9) {
        best = q;
        best_group = group;
      }
    }
    av_plot_add(chart, "modularity", step, q);
  }

  av_note(t, "The split with the highest modularity is the answer");
  show(g, t, shown, best_group);
  av_set(t, "modularity", av_real(best));
  for (int k = 0; k < m; k++) {
    int u = ends[k].first;
    int v = ends[k].second;
    av_graph_mark_edge(g, u, v, best_group[u] == best_group[v] ? "done" : "rejected");
  }
  *best_out = best;
  return best_group;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Most crossed");
  av_legend(t, "rejected", "Removed");
  av_legend(t, "done", "Inside a community");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  const char *series[] = {"modularity"};
  AvPlot *chart = av_plot(t, "modularity", series, 1, "edges removed", "modularity");
  double best;
  girvan_newman(g, chart, t, &best);
}

ALGOVIZ_TOPIC("graphs/girvan-newman", run);
