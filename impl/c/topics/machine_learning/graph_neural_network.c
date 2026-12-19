// Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//
// One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
// with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
// rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
// labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
#include "algoviz/topic.h"

// The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias.
typedef struct {
  double own;
  double neighbours;
  double bias;
} Layer;

static double update(const Layer *layer, double state, double message) {
  return av_tanh(layer->own * state + layer->neighbours * message + layer->bias);
}

// Each node's neighbours, in input order, for the rounds that are not shown edge by edge.
static AvInts *neighbour_lists(const AvGraph *graph) {
  AvInts *lists = AV_NEW(AvInts, av_graph_size(graph));
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    av_push(&lists[edge.u], edge.v);
    av_push(&lists[edge.v], edge.u);
  }
  return lists;
}

// One round. Every node reads the states of the round before; none sees a neighbour's new state.
static double *message_round(AvGraph *graph, const AvInts *adjacent, const Layer *layer, const double *states,
                             bool detailed) {
  double *fresh = AV_NEW(double, av_graph_size(graph));
  for (int v = 0; v < av_graph_size(graph); v++) {
    double total = 0.0;
    if (detailed) {
      for (int k = 0; k < av_graph_degree(graph, v); k++) {
        const int u = av_graph_neighbor(graph, v, k);
        total += states[u];
      }
    } else {
      for (int k = 0; k < adjacent[v].len; k++) total += states[adjacent[v].items[k]];
    }
    const int count = adjacent[v].len;
    const double message = count > 0 ? total / (double)count : 0.0;
    fresh[v] = update(layer, states[v], message);
  }
  return fresh;
}

// The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call.
static int read_out(double state, double margin) {
  if (state > margin) return 0;
  if (state < -margin) return 1;
  return -1;
}

// Write every node's state beside it and colour the node by what the readout would say now.
static void show(AvGraph *graph, const double *states, int *shown, double margin) {
  for (int v = 0; v < av_graph_size(graph); v++) {
    av_graph_set_value(graph, v, states[v]);
    const int label = read_out(states[v], margin);
    if (label != shown[v]) {
      av_graph_mark_node(graph, v, label == 0 ? "done" : label == 1 ? "target" : "idle");
      shown[v] = label;
    }
  }
}

static double largest(const double *values, int n) {
  double best = values[0];
  for (int k = 1; k < n; k++) {
    if (best < values[k]) best = values[k];
  }
  return best;
}

static double smallest(const double *values, int n) {
  double best = values[0];
  for (int k = 1; k < n; k++) {
    if (values[k] < best) best = values[k];
  }
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *graph = av_graph(t, "graph", av_get(input, "graph"), NULL);
  const AvJson *weights = av_get(input, "weights");
  const Layer layer = {av_get_real(weights, "self"), av_get_real(weights, "neighbours"), av_get_real(weights, "bias")};
  const double margin = av_get_real(input, "margin");
  const int n = av_len(av_get(input, "features"));
  double *states = av_as_reals(av_get(input, "features"));
  const int *truth = av_as_ints(av_get(input, "truth"));
  const AvInts *adjacent = neighbour_lists(graph);
  av_legend(t, "done", "Class A");
  av_legend(t, "target", "Class B");
  AvPlot *chart = av_plot(t, "states", ((const char *[]){"largest", "smallest"}), 2, "round", "state");

  int *shown = AV_NEW(int, av_graph_size(graph));
  for (int v = 0; v < av_graph_size(graph); v++) shown[v] = -1;
  av_set(t, "round", av_int(0));
  show(graph, states, shown, margin);
  av_plot_add(chart, "largest", 0, largest(states, n));
  av_plot_add(chart, "smallest", 0, smallest(states, n));

  const int rounds = (int)av_get_int(input, "rounds");
  const int detail = (int)av_get_int(input, "detail");
  for (int r = 1; r <= rounds; r++) {
    av_set(t, "round", av_int(r));
    states = message_round(graph, adjacent, &layer, states, r <= detail);
    if (r == detail && rounds > detail) {
      av_note(t, "Later rounds repeat exactly these steps: from here on only the new states are shown");
    }
    show(graph, states, shown, margin);
    const double high = largest(states, n);
    const double low = smallest(states, n);
    av_plot_add(chart, "largest", r, high);
    av_plot_add(chart, "smallest", r, low);
    av_set(t, "spread", av_real(high - low));
  }

  int correct = 0;
  int undecided = 0;
  for (int v = 0; v < n; v++) {
    const int label = read_out(states[v], margin);
    if (label == -1) {
      undecided++;
    } else if (label == truth[v]) {
      correct++;
    }
  }
  av_set(t, "correct", av_int(correct));
  av_set(t, "undecided", av_int(undecided));
  const int wrong = av_graph_size(graph) - correct - undecided;
  if (undecided > 0) {
    av_notef(t, "After %d rounds %d nodes are still undecided: nothing has reached them, or it has faded", rounds, undecided);
  } else if (wrong > 0) {
    av_notef(t, "After %d rounds the states are nearly equal and %d nodes carry the other community's label", rounds, wrong);
  } else {
    av_notef(t, "After %d rounds every node carries its own community's label", rounds);
  }
}

ALGOVIZ_TOPIC("machine-learning/graph-neural-network", run);
