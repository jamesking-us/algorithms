// Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
// lightest cut found over many independent runs.
#include "algoviz/topic.h"

// The total weight of the edges with one end on each side.
static int cut_weight(const AvGraph *g, const bool *side) {
  int total = 0;
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    if (side[e.u] != side[e.v]) total += (int)e.weight;
  }
  return total;
}

// The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side).
static int true_minimum(const AvGraph *g) {
  const int n = av_graph_size(g);
  int best = -1;
  bool *side = AV_NEW(bool, n);
  for (int mask = 1; mask < (1 << (n - 1)); mask++) {
    side[0] = false;
    for (int u = 1; u < n; u++) side[u] = ((mask >> (u - 1)) & 1) == 1;
    const int weight = cut_weight(g, side);
    if (best == -1 || weight < best) best = weight;
  }
  return best;
}

// One run: while more than two groups remain, pick an edge between two groups at random, with probability
// in proportion to its weight, and merge its groups. Returns the group of each node at the end.
static int *contract(AvGraph *g, AvPrng *prng, AvTracer *t) {
  const int m = av_graph_edge_count(g);
  AvEdge *edges = AV_NEW(AvEdge, m);
  for (int k = 0; k < m; k++) edges[k] = av_graph_edge(g, k);
  const int n = av_graph_size(g);
  int *group = AV_NEW(int, n);  // every node starts as a group of its own
  for (int u = 0; u < n; u++) group[u] = u;
  bool *inside = AV_NEW(bool, m);  // whether the edge now joins two nodes of one group
  int groups = n;
  while (groups > 2) {
    int total = 0;
    for (int k = 0; k < m; k++) {
      if (group[edges[k].u] != group[edges[k].v]) total += (int)edges[k].weight;
    }
    if (total == 0) break;  // the graph is not connected: the groups left are already cut apart by nothing
    int pick = av_prng_next_int(prng, total);  // a point along the crossing edges laid end to end
    int chosen = -1;
    for (int k = 0; k < m; k++) {
      const AvEdge e = edges[k];
      if (group[e.u] != group[e.v]) {
        if (pick < (int)e.weight) {
          chosen = k;
          break;
        }
        pick -= (int)e.weight;
      }
    }
    const int u = edges[chosen].u;
    const int v = edges[chosen].v;
    const int keep = group[u];
    const int gone = group[v];
    av_graph_mark_edge(g, u, v, "tree");
    inside[chosen] = true;
    for (int x = 0; x < n; x++) {
      if (group[x] == gone) group[x] = keep;
    }
    groups--;
    av_set(t, "groups", av_int(groups));
    for (int k = 0; k < m; k++) {
      if (!inside[k] && group[edges[k].u] == group[edges[k].v]) {
        inside[k] = true;
        av_graph_mark_edge(g, edges[k].u, edges[k].v, "rejected");  // a loop on the merged group: it can never be cut
      }
    }
  }
  return group;
}

// Colour the two groups and the edges between them.
static void show_cut(AvGraph *g, const int *group) {
  for (int u = 0; u < av_graph_size(g); u++) av_graph_mark_node(g, u, group[u] == group[0] ? "active" : "done");
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    if (group[e.u] != group[e.v]) av_graph_mark_edge(g, e.u, e.v, "target");
  }
}

static void clear_graph(AvGraph *g) {
  for (int u = 0; u < av_graph_size(g); u++) av_graph_mark_node(g, u, "idle");
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    av_graph_mark_edge(g, e.u, e.v, "idle");
  }
}

// Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step.
static int karger(AvGraph *g, int runs, int shown, AvPrng *prng, AvTracer *t) {
  const int n = av_graph_size(g);
  const int minimum = true_minimum(g);
  const char *series[] = {"cut found", "best so far"};
  const char *steps[] = {"best so far"};
  AvPlot *chart = av_plot_with(t, "cuts", series, 2, "run", "cut weight",
                               ((AvPlotOptions){.steps = steps, .step_count = 1}));
  av_plot_reference(chart, "minimum cut", minimum);
  int best = -1;
  int *best_group = NULL;
  int hits = 0;
  bool *side = AV_NEW(bool, n);
  for (int run = 1; run <= runs; run++) {
    const bool quiet = run > shown;
    if (run == shown + 1) {
      av_notef(t, "Skipping ahead: the other %d runs are shown only on the chart", runs - shown);
    }
    if (quiet) av_pause(t);
    av_set(t, "run", av_int(run));
    if (run > 1) clear_graph(g);
    int *group = contract(g, prng, t);
    for (int u = 0; u < n; u++) side[u] = group[u] == group[0];
    const int cut = cut_weight(g, side);
    show_cut(g, group);
    av_resume(t);
    if (!quiet) {
      av_notef(t, "Run %d: two groups remain, and the edges between them weigh %d", run, cut);
    }
    if (cut == minimum) hits++;
    if (best == -1 || cut < best) {
      best = cut;
      best_group = group;
    }
    av_plot_add(chart, "cut found", run, cut);
    av_plot_add(chart, "best so far", run, best);
  }
  if (runs > shown) {
    clear_graph(g);
    show_cut(g, best_group);
  }
  av_set(t, "best cut", av_int(best));
  av_set(t, "runs that found the minimum", av_int(hits));
  const int pairs = n * (n - 1) / 2;
  av_notef(t,
           "%d of %d runs found a cut of weight %d, the minimum. For %d nodes the theory promises at least 1 run in %d: "
           "%d runs all miss with probability below 1/e, and %d times ln n runs below 1/n",
           hits, runs, minimum, n, pairs, pairs, pairs);
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "Contracted");
  av_legend(t, "rejected", "Inside a group");
  av_legend(t, "target", "Cut edge");
  av_legend(t, "active", "Side of the first node");
  av_legend(t, "done", "Other side");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  karger(g, (int)av_get_int(input, "runs"), (int)av_get_int(input, "shown"), &prng, t);
}

ALGOVIZ_TOPIC("graphs/karger-min-cut", run);
