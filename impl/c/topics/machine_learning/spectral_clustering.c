// Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//
// Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
// one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
// (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
// smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
// linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
// iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
// direction that grows fastest once the constant direction is taken out at every step.
#include "algoviz/topic.h"

typedef struct {
  double x, y;
} Point;

typedef struct {
  int u, v;
} Link;
typedef AV_VEC(Link) Links;

typedef struct {
  double distance;
  int index;
} Near;

static int by_distance(const void *a, const void *b) {
  const Near *p = a;
  const Near *q = b;
  if (p->distance != q->distance) return p->distance < q->distance ? -1 : 1;
  return (p->index > q->index) - (p->index < q->index);
}

// Edges (i, j), i < j, wherever j is among the k nearest points of i or i among those of j.
// Ties in distance go to the point that comes first.
static Links nearest_neighbour_edges(const Point *points, int n, int k) {
  bool *linked = AV_NEW(bool, n * n);
  Near *order = AV_NEW(Near, n);
  for (int i = 0; i < n; i++) {
    int count = 0;
    for (int j = 0; j < n; j++) {
      if (j != i) {
        const double dx = points[i].x - points[j].x;
        const double dy = points[i].y - points[j].y;
        order[count++] = (Near){dx * dx + dy * dy, j};
      }
    }
    av_sort(order, count, sizeof order[0], by_distance);
    const int take = count < k ? count : k;
    for (int m = 0; m < take; m++) {
      const int j = order[m].index;
      linked[i * n + j] = true;
      linked[j * n + i] = true;
    }
  }
  Links edges = {0};
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      if (linked[i * n + j]) av_push(&edges, (Link){i, j});
    }
  }
  return edges;
}

// Take out the constant direction (subtract the mean) and scale to length 1.
static void deflate_and_normalise(double *v, int n) {
  double mean = 0.0;
  for (int i = 0; i < n; i++) mean += v[i];
  mean /= (double)n;
  double length = 0.0;
  for (int i = 0; i < n; i++) {
    v[i] -= mean;
    length += v[i] * v[i];
  }
  length = sqrt(length);
  if (length > 0.0) {
    for (int i = 0; i < n; i++) v[i] /= length;
  }
}

// v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes.
static double rayleigh(const double *v, const Links *edges) {
  double total = 0.0;
  for (int k = 0; k < edges->len; k++) {
    const double d = v[edges->items[k].u] - v[edges->items[k].v];
    total += d * d;
  }
  return total;
}

static void show(AvGraph *graph, AvPlot *chart, AvTracer *t, const double *v, int n, const Links *edges, int iteration) {
  av_set(t, "iteration", av_int(iteration));
  for (int i = 0; i < n; i++) av_graph_set_value(graph, i, v[i]);
  const double estimate = rayleigh(v, edges);
  av_set(t, "v . L v", av_real(estimate));
  av_plot_add(chart, "v . L v", iteration, estimate);
}

// Power iteration with c I - L, keeping the vector at right angles to the constant vector.
//
// The first `shown` multiplications are shown, then one in `every`, and the last.
static double *fiedler_vector(AvGraph *graph, AvPlot *chart, AvTracer *t, uint64_t seed, int max_iterations, int shown,
                              int every, double tolerance) {
  const int n = av_graph_size(graph);
  Links edges = {0};
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge e = av_graph_edge(graph, k);
    av_push(&edges, (Link){e.u, e.v});
  }
  AvInts *neighbours = AV_NEW(AvInts, n);
  for (int k = 0; k < edges.len; k++) {
    const Link link = edges.items[k];
    av_push(&neighbours[link.u], link.v);
    av_push(&neighbours[link.v], link.u);
  }
  double shift = 0.0;  // c = twice the largest degree: no eigenvalue of L is larger
  for (int i = 0; i < n; i++) {
    const double degree = 2.0 * (double)neighbours[i].len;
    if (shift < degree) shift = degree;
  }
  av_set(t, "c", av_real(shift));
  AvPrng prng = av_prng(seed);
  double *v = AV_NEW(double, n);
  for (int i = 0; i < n; i++) v[i] = 2.0 * av_prng_next_double(&prng) - 1.0;
  deflate_and_normalise(v, n);
  show(graph, chart, t, v, n, &edges, 0);
  int iteration = 0;
  while (iteration < max_iterations) {
    iteration++;
    double *w = AV_NEW(double, n);
    for (int i = 0; i < n; i++) {
      double total = (shift - (double)neighbours[i].len) * v[i];  // (c I - L) v, one row at a time
      for (int k = 0; k < neighbours[i].len; k++) total += v[neighbours[i].items[k]];
      w[i] = total;
    }
    deflate_and_normalise(w, n);
    double change = 0.0;
    for (int i = 0; i < n; i++) change += (w[i] - v[i]) * (w[i] - v[i]);
    v = w;
    const bool settled = change < tolerance * tolerance;
    if (iteration <= shown || iteration % every == 0 || settled || iteration == max_iterations) {
      show(graph, chart, t, v, n, &edges, iteration);
    }
    if (settled) break;
    if (iteration == shown && shown < max_iterations) {
      av_notef(t, "Skipping ahead: showing one multiplication in %d", every);
    }
  }
  return v;
}

// Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut.
static int *split(AvGraph *graph, AvTracer *t, const double *v, int n) {
  int *side = AV_NEW(int, n);
  for (int i = 0; i < n; i++) side[i] = v[i] >= 0.0 ? 0 : 1;
  for (int i = 0; i < n; i++) av_graph_mark_node(graph, i, side[i] == 0 ? "visited" : "done");
  int cut = 0;
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge e = av_graph_edge(graph, k);
    if (side[e.u] != side[e.v]) {
      av_graph_mark_edge(graph, e.u, e.v, "rejected");
      cut++;
    }
  }
  av_set(t, "edges cut", av_int(cut));
  return side;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Cluster 1");
  av_legend(t, "done", "Cluster 2");
  av_legend(t, "rejected", "Cut");
  const AvJson *box = av_get(input, "plane");
  const AvJson *given = av_get(input, "points");
  const int n = av_len(given);
  Point *points = AV_NEW(Point, n);
  for (int i = 0; i < n; i++) points[i] = (Point){av_at_real(av_at(given, i), 0), av_at_real(av_at(given, i), 1)};
  const Links edges = nearest_neighbour_edges(points, n, (int)av_get_int(input, "k"));
  const double width = av_get_real(box, "x_max") - av_get_real(box, "x_min");
  const double height = av_get_real(box, "y_max") - av_get_real(box, "y_min");
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(false));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int i = 0; i < n; i++) {
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(av_format("%c", (char)('A' + i))));
    av_json_put(node, "x", av_real((points[i].x - av_get_real(box, "x_min")) / width));
    av_json_put(node, "y", av_real((av_get_real(box, "y_max") - points[i].y) / height));
  }
  AvJson *links = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < edges.len; k++) av_json_push(links, av_int_list(((int[]){edges.items[k].u, edges.items[k].v}), 2));
  AvGraph *graph = av_graph(t, "neighbours", spec, NULL);
  AvPlot *chart = av_plot(t, "cut size", ((const char *[]){"v . L v"}), 1, "iteration", "v . L v");
  const double *v = fiedler_vector(graph, chart, t, (uint64_t)av_get_int(input, "seed"),
                                   (int)av_get_int(input, "max_iterations"), (int)av_get_int(input, "shown"),
                                   (int)av_get_int(input, "every"), av_get_real(input, "tolerance"));
  split(graph, t, v, n);
}

ALGOVIZ_TOPIC("machine-learning/spectral-clustering", run);
