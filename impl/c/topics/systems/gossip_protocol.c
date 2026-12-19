// Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
// spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
// heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
// reaches everyone in a number of rounds that grows like the logarithm of the size.
#include "algoviz/topic.h"

// Spread a rumour from source and return the round in which each node heard it (-1 if never).
// mode is "push", "pull" or "push-pull". Each spreader pushes to `fanout` random neighbours a round;
// with stop > 0, a spreader that finds it told someone who already knew loses interest with
// probability 1 / stop.
static int *gossip(AvGraph *g, AvTracer *t, uint64_t seed, int source, const char *mode, int fanout, int stop,
                   int max_rounds) {
  const int n = av_graph_size(g);
  AvInts *neighbours = AV_NEW(AvInts, n);
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    const AvEdge e = av_graph_edge(g, k);
    av_push(&neighbours[e.u], e.v);
    av_push(&neighbours[e.v], e.u);
  }
  AvPrng prng = av_prng(seed);
  const bool push = strcmp(mode, "pull") != 0;
  const bool pull = strcmp(mode, "push") != 0;
  int *heard = AV_NEW(int, n);  // the round each node heard the rumour
  for (int u = 0; u < n; u++) heard[u] = -1;
  bool *spreading = AV_NEW(bool, n);
  const char *series[] = {"informed"};
  AvPlot *chart = av_plot(t, "informed", series, 1, "round", "nodes");

  heard[source] = 0;
  spreading[source] = true;
  av_graph_mark_node(g, source, "done");
  av_graph_set_value(g, source, 0);
  int informed = 1;
  av_plot_add(chart, "informed", 0, informed);
  int rounds = 0;
  while (informed < n && rounds < max_rounds) {
    bool anyone = false;
    for (int u = 0; u < n; u++) anyone = anyone || spreading[u];
    if (!pull && !anyone) break;  // nobody is telling the rumour any more
    rounds++;
    av_set(t, "round", av_int(rounds));
    AvInts told = {0};  // nodes that heard it this round; they spread it from the next round on
    if (push) {
      for (int u = 0; u < n; u++) {
        if (!spreading[u] || neighbours[u].len == 0) continue;
        for (int k = 0; k < fanout; k++) {
          const int v = neighbours[u].items[av_prng_next_int(&prng, neighbours[u].len)];
          av_graph_inspect(g, u, v);
          if (heard[v] == -1) {
            heard[v] = rounds;
            av_push(&told, v);
            av_graph_mark_edge(g, u, v, "tree");
            av_graph_mark_node(g, v, "frontier");
            av_graph_set_value(g, v, rounds);
          } else if (stop > 0 && av_prng_next_int(&prng, stop) == 0) {
            spreading[u] = false;  // it already knew: lose interest
            av_graph_mark_node(g, u, "visited");
            break;
          }
        }
      }
    }
    if (pull) {
      for (int v = 0; v < n; v++) {
        if (heard[v] != -1 || neighbours[v].len == 0) continue;
        const int u = neighbours[v].items[av_prng_next_int(&prng, neighbours[v].len)];
        av_graph_inspect(g, v, u);
        if (heard[u] != -1 && heard[u] < rounds) {  // u knew before this round began
          heard[v] = rounds;
          av_push(&told, v);
          av_graph_mark_edge(g, u, v, "tree");
          av_graph_mark_node(g, v, "frontier");
          av_graph_set_value(g, v, rounds);
        }
      }
    }
    for (int k = 0; k < told.len; k++) {
      spreading[told.items[k]] = true;
      av_graph_mark_node(g, told.items[k], "done");
    }
    informed += told.len;
    av_plot_add(chart, "informed", rounds, informed);
  }

  if (informed == n) {
    av_notef(t, "Every node has heard the rumour after %d rounds", rounds);
  } else {
    av_notef(t, "%d of %d nodes have not heard the rumour", n - informed, n);
  }
  return heard;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Informed");
  av_legend(t, "frontier", "Just heard");
  av_legend(t, "visited", "Lost interest");
  av_legend(t, "tree", "Told");
  AvGraph *g = av_graph(t, "network", av_get(input, "graph"), NULL);
  gossip(g, t, (uint64_t)av_get_int(input, "seed"), (int)av_get_int(input, "source"), av_get_str(input, "mode"),
         (int)av_get_int(input, "fanout"), (int)av_get_int(input, "stop"), (int)av_get_int(input, "max_rounds"));
}

ALGOVIZ_TOPIC("systems/gossip-protocol", run);
