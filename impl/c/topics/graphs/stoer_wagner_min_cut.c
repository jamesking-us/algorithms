// Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.
#include "algoviz/topic.h"

// An undirected weighted graph whose nodes can be merged.
// Each surviving node stands for a group of the original nodes. `weight[a][b]` is the total
// weight of the edges between groups a and b, and one of those edges, `carrier[a][b]`, is shown
// with that total; any others between the two groups are ruled out.
typedef struct {
  AvGraph *g;
  int edges;
  int *tail;
  int *head;
  int *original;
  int **weight;
  int **carrier;  // an edge between the two groups, or -1
  AvInts *members;
  bool *alive;
  bool *shown;     // whether the node has a number beside it
  bool *absorbed;  // whether the edge is ruled out
} Contraction;

static Contraction new_contraction(AvGraph *g) {
  const int n = av_graph_size(g);
  Contraction net = {0};
  net.g = g;
  net.weight = AV_NEW(int *, n);
  net.carrier = AV_NEW(int *, n);
  for (int u = 0; u < n; u++) {
    net.weight[u] = AV_NEW(int, n);
    net.carrier[u] = AV_NEW(int, n);
    for (int v = 0; v < n; v++) net.carrier[u][v] = -1;
  }
  net.alive = AV_NEW(bool, n);
  net.shown = AV_NEW(bool, n);
  for (int u = 0; u < n; u++) net.alive[u] = true;
  net.edges = av_graph_edge_count(g);
  net.tail = AV_NEW(int, net.edges);
  net.head = AV_NEW(int, net.edges);
  net.original = AV_NEW(int, net.edges);
  for (int k = 0; k < net.edges; k++) {
    AvEdge edge = av_graph_edge(g, k);
    net.tail[k] = edge.u;
    net.head[k] = edge.v;
    net.original[k] = (int)edge.weight;
  }
  for (int k = 0; k < net.edges; k++) {
    int u = net.tail[k];
    int v = net.head[k];
    net.weight[u][v] += net.original[k];
    net.weight[v][u] += net.original[k];
    net.carrier[u][v] = k;
    net.carrier[v][u] = k;
  }
  net.members = AV_NEW(AvInts, n);
  for (int u = 0; u < n; u++) {
    av_push(&net.members[u], u);
  }
  net.absorbed = AV_NEW(bool, net.edges);
  return net;
}

// Groups a and b are joined by this total weight: show it on the edge that carries it.
static void connect(Contraction *net, int a, int b, int total) {
  net->weight[a][b] = total;
  net->weight[b][a] = total;
  int k = net->carrier[a][b];
  av_graph_set_weight(net->g, net->tail[k], net->head[k], total);
}

// Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`.
static void merge(Contraction *net, int keep, int gone) {
  int k = net->carrier[keep][gone];
  if (k != -1) {
    net->absorbed[k] = true;
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "rejected");  // inside one group now: no cut can use it
  }
  for (int x = 0; x < av_graph_size(net->g); x++) {
    if (net->alive[x] && x != keep && x != gone && net->weight[gone][x] > 0) {
      if (net->carrier[keep][x] == -1) {
        net->carrier[keep][x] = net->carrier[gone][x];  // the edge out of `gone` carries on as it is
        net->carrier[x][keep] = net->carrier[gone][x];
        net->weight[keep][x] = net->weight[gone][x];
        net->weight[x][keep] = net->weight[gone][x];
      } else {
        connect(net, keep, x, net->weight[keep][x] + net->weight[gone][x]);
        int other = net->carrier[gone][x];
        net->absorbed[other] = true;
        av_graph_mark_edge(net->g, net->tail[other], net->head[other], "rejected");  // its weight now counts on the other edge
      }
    }
  }
  net->alive[gone] = false;
  for (int i = 0; i < net->members[gone].len; i++) av_push(&net->members[keep], net->members[gone].items[i]);
  av_graph_mark_node(net->g, gone, "rejected");
}

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return (x > y) - (x < y);
}

static const char *names(const AvGraph *g, const AvInts *members) {
  AvInts group = av_ints_copy(members);
  av_sort(group.items, group.len, sizeof group.items[0], compare_ints);
  const char *text = av_graph_label(g, group.items[0]);
  for (int i = 1; i < group.len; i++) {
    text = av_format("%s%s%s", text, i + 1 == group.len ? " and " : ", ", av_graph_label(g, group.items[i]));
  }
  return text;
}

typedef struct {
  int before;  // the second last group added
  int last;    // the last group added
  int cut;     // the weight joining the last group to all the others: the cut of the phase
} Phase;

// Add the groups one at a time, always the one joined most heavily to those already added.
static Phase phase(Contraction *net) {
  AvGraph *g = net->g;
  const int n = av_graph_size(g);
  bool *added = AV_NEW(bool, n);
  int *joined = AV_NEW(int, n);  // the weight joining each group to the groups added so far
  int remaining = 0;
  int current = n;
  for (int u = 0; u < n; u++) {
    if (net->alive[u]) {
      remaining++;
      if (current == n) current = u;
    }
  }
  int before = -1;
  while (true) {
    added[current] = true;
    remaining--;
    av_graph_mark_node(g, current, "visited");
    if (remaining == 0) {
      break;
    }
    for (int x = 0; x < n; x++) {
      if (net->alive[x] && !added[x] && net->weight[current][x] > 0) {
        int k = net->carrier[current][x];
        av_graph_inspect(g, net->tail[k], net->head[k]);
        joined[x] += net->weight[current][x];
        av_graph_set_value(g, x, joined[x]);
        net->shown[x] = true;
      }
    }
    int best = -1;
    for (int x = 0; x < n; x++) {
      if (net->alive[x] && !added[x] && (best == -1 || joined[x] > joined[best])) {
        best = x;
      }
    }
    before = current;
    current = best;
  }
  av_graph_mark_node(g, before, "pivot");
  av_graph_mark_node(g, current, "target");
  return (Phase){before, current, joined[current]};
}

// Return the weight of a minimum cut and fill in, for each node, whether it is on the first side of it.
static int min_cut(AvGraph *g, AvTracer *t, bool *on_side) {
  Contraction net = new_contraction(g);
  const int n = av_graph_size(g);
  int best = -1;
  AvInts side = {0};
  for (int number = 1; number < n; number++) {
    av_set(t, "phase", av_int(number));
    if (number > 1) {
      for (int u = 0; u < n; u++) {  // wipe the last phase's marks and numbers
        if (net.alive[u]) {
          av_graph_mark_node(g, u, "idle");
          if (net.shown[u]) {
            net.shown[u] = false;
            av_graph_clear_value(g, u);
          }
        }
      }
    }
    Phase result = phase(&net);
    av_set(t, "cut of the phase", av_int(result.cut));
    av_notef(t, "Cut of the phase: %s against the rest, weight %d", names(g, &net.members[result.last]), result.cut);
    if (best == -1 || result.cut < best) {
      best = result.cut;
      side = av_ints_copy(&net.members[result.last]);
      av_set(t, "best cut", av_int(best));
    }
    merge(&net, result.before, result.last);
  }

  // Show the best cut on the original graph.
  for (int u = 0; u < n; u++) on_side[u] = false;
  for (int i = 0; i < side.len; i++) {
    on_side[side.items[i]] = true;
  }
  for (int u = 0; u < n; u++) {
    if (net.shown[u]) {
      av_graph_clear_value(g, u);
    }
    av_graph_mark_node(g, u, on_side[u] ? "visited" : "idle");
  }
  for (int k = 0; k < net.edges; k++) {
    int u = net.tail[k];
    int v = net.head[k];
    if ((int)av_graph_weight(g, u, v) != net.original[k]) {
      av_graph_set_weight(g, u, v, net.original[k]);
    }
    if (on_side[u] != on_side[v]) {
      av_graph_mark_edge(g, u, v, "target");
    } else if (net.absorbed[k]) {
      av_graph_mark_edge(g, u, v, "idle");
    }
  }
  if (n > 1) {
    av_notef(t, "The lightest cut of any phase is a minimum cut: %s against the rest, weight %d", names(g, &side), best);
  }
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  min_cut(g, t, AV_NEW(bool, av_graph_size(g)));
}

ALGOVIZ_TOPIC("graphs/stoer-wagner-min-cut", run);
