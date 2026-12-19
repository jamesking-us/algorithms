// Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.
#include <math.h>

#include "algoviz/topic.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

static double squared_distance(const AvPlane *plane, int a, int b) {
  const double dx = av_plane_x(plane, a) - av_plane_x(plane, b);
  const double dy = av_plane_y(plane, a) - av_plane_y(plane, b);
  return dx * dx + dy * dy;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

static int min_int(int a, int b) { return b < a ? b : a; }
static int max_int(int a, int b) { return a < b ? b : a; }

// Single linkage keeps the nearer of two distances, complete linkage the farther.
static double linked(const char *linkage, double a, double b) {
  if (strcmp(linkage, "single") == 0) return b < a ? b : a;
  return a < b ? b : a;
}

// Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete.
static bool beats(const char *linkage, double distance, double best) {
  return strcmp(linkage, "single") == 0 ? distance < best : distance > best;
}

// The two points, one from each cluster, whose distance is the clusters' linkage distance.
static void witnesses(const AvPlane *plane, const char *linkage, const AvInts *first, const AvInts *second, int *p,
                      int *q) {
  *p = first->items[0];
  *q = second->items[0];
  double best_distance = squared_distance(plane, first->items[0], second->items[0]);
  for (int a = 0; a < first->len; a++) {
    for (int b = 0; b < second->len; b++) {
      const double distance = squared_distance(plane, first->items[a], second->items[b]);
      if (beats(linkage, distance, best_distance)) {
        *p = first->items[a];
        *q = second->items[b];
        best_distance = distance;
      }
    }
  }
}

// Merge clusters until `clusters` are left, and group the points by the cluster they end in.
//
// The table keeps the distance between every two clusters, in the row of the lower-numbered
// one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
// cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
static void agglomerate(AvPlane *plane, AvGrid *table, AvNodes *tree, AvTracer *t, const int *points, int n,
                        const char *linkage, int clusters) {
  AvInts *members = AV_NEW(AvInts, n);
  AvNode **roots = AV_NEW(AvNode *, n);
  for (int i = 0; i < n; i++) {
    av_push(&members[i], points[i]);
    roots[i] = av_nodes_create_label(tree, 1, av_format("%c", LETTERS[i]));
  }
  bool *alive = AV_NEW(bool, n);
  for (int i = 0; i < n; i++) alive[i] = true;

  // Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      av_plane_pair(plane, points[i], points[j]);
      av_grid_set_real(table, i, j, squared_distance(plane, points[i], points[j]));
    }
  }

  int left = n;
  int merges = 0;
  while (left > clusters) {
    // The closest two clusters still alive; the first such pair in reading order wins a tie.
    int best_i = -1;
    int best_j = -1;
    for (int i = 0; i < n; i++) {
      for (int j = i + 1; j < n; j++) {
        if (alive[i] && alive[j] &&
            (best_i < 0 || av_grid_real_value(table, i, j) < av_grid_real_value(table, best_i, best_j))) {
          best_i = i;
          best_j = j;
        }
      }
    }
    const double distance = av_grid_get_real(table, best_i, best_j);
    av_grid_mark(table, best_i, best_j, "path");
    av_set(t, "merge distance", av_real(distance));
    int p = 0;
    int q = 0;
    witnesses(plane, linkage, &members[best_i], &members[best_j], &p, &q);
    av_plane_pair(plane, p, q);
    merges++;
    const double line[4] = {av_plane_x(plane, p), av_plane_y(plane, p), av_plane_x(plane, q), av_plane_y(plane, q)};
    av_plane_path(plane, av_format("merge %d", merges), line, 2, false, NULL);

    const int size = members[best_i].len + members[best_j].len;
    AvNode *node = av_nodes_create_label(tree, size, decimal(distance));
    av_node_set_child(node, "a", roots[best_i]);
    av_node_set_child(node, "b", roots[best_j]);
    roots[best_i] = node;
    roots[best_j] = NULL;
    for (int k = 0; k < members[best_j].len; k++) av_push(&members[best_i], members[best_j].items[k]);
    alive[best_j] = false;
    left--;

    // The merged cluster's distance to each other cluster, then row and column j are no longer needed.
    for (int c = 0; c < n; c++) {
      if (alive[c] && c != best_i) {
        const double to_i = av_grid_get_real(table, min_int(best_i, c), max_int(best_i, c));
        const double to_j = av_grid_get_real(table, min_int(best_j, c), max_int(best_j, c));
        av_grid_set_real(table, min_int(best_i, c), max_int(best_i, c), linked(linkage, to_i, to_j));
      }
    }
    for (int c = 0; c < n; c++) {
      if (alive[c] || c == best_i) av_grid_clear(table, min_int(best_j, c), max_int(best_j, c));
    }
    av_grid_mark(table, best_i, best_j, "idle");
  }

  int result = 0;
  for (int i = 0; i < n; i++) {
    if (alive[i]) {
      for (int k = 0; k < members[i].len; k++) av_plane_group(plane, members[i].items[k], result);
      result++;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Closest pair");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int n = av_len(items);
  int *points = AV_NEW(int, n);
  const char **names = AV_NEW(const char *, n + 1);
  for (int i = 0; i < n; i++) {
    const AvJson *at = av_at(items, i);
    const char *name = av_format("%c", LETTERS[i]);
    points[i] = av_plane_add_labelled(plane, av_at_real(at, 0), av_at_real(at, 1), name, "dot");
    names[i] = name;
  }
  AvGrid *table = av_table(t, "distances", names, n, names, n);
  AvNodes *tree = av_nodes(t, "dendrogram", "tree");
  const char *linkage = av_get_str(input, "linkage");
  av_set(t, "linkage", av_str(linkage));
  agglomerate(plane, table, tree, t, points, n, linkage, (int)av_get_int(input, "clusters"));
}

ALGOVIZ_TOPIC("machine-learning/hierarchical-clustering", run);
