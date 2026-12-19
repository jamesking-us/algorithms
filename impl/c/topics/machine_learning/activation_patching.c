// Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//
// The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
// component at a time, the corrupted run is repeated with that component's activation overwritten by its
// value from the clean run. How far the output moves back towards the clean output is that component's
// share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
#include "algoviz/topic.h"

typedef struct {
  int from;
  double weight;
} Incoming;
typedef AV_VEC(Incoming) Incomings;

// A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's activation into v.
//
// Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every other
// node adds up what its edges bring and applies ReLU, except the last node, the output, which only adds.
typedef struct {
  int size;
  Incomings *incoming;
  AvInts inputs;
  int output;
} Network;

static Network new_network(const AvGraph *graph) {
  Network network = {av_graph_size(graph), AV_NEW(Incomings, av_graph_size(graph)), {0}, av_graph_size(graph) - 1};
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    av_push(&network.incoming[edge.v], (Incoming){edge.u, edge.weight});
  }
  for (int v = 0; v < network.size; v++) {
    if (network.incoming[v].len == 0) av_push(&network.inputs, v);
  }
  return network;
}

// The units that can be patched: everything between the inputs and the output.
static AvInts components_of(const Network *network) {
  AvInts units = {0};
  for (int v = 0; v < network->size; v++) {
    if (network->incoming[v].len > 0 && v != network->output) av_push(&units, v);
  }
  return units;
}

// Units held at fixed values, searched in order.
typedef struct {
  AvInts units;
  AvReals values;
} Patch;

// Every node's activation for the given input values. A patched node takes the given value instead.
static double *run_network(const Network *network, const double *values, const Patch *patch) {
  double *activation = AV_NEW(double, network->size);
  for (int k = 0; k < network->inputs.len; k++) activation[network->inputs.items[k]] = values[k];
  for (int v = 0; v < network->size; v++) {
    const int held = patch ? av_ints_index(&patch->units, v) : -1;
    if (held >= 0) {
      activation[v] = patch->values.items[held];
    } else if (network->incoming[v].len > 0) {
      double total = 0.0;
      for (int k = 0; k < network->incoming[v].len; k++) {
        const Incoming in = network->incoming[v].items[k];
        total += in.weight * activation[in.from];
      }
      activation[v] = v == network->output || total > 0.0 ? total : 0.0;
    }
  }
  return activation;
}

// What is on screen beside each node, if anything.
typedef struct {
  bool *has;
  double *value;
} Shown;

// Show a run node by node: each node's incoming edges light up, then its activation appears.
static void show_forward(const Network *network, AvGraph *graph, Shown *shown, const double *activation) {
  for (int v = 0; v < network->size; v++) {
    for (int k = 0; k < network->incoming[v].len; k++) av_graph_inspect(graph, network->incoming[v].items[k].from, v);
    av_graph_set_value(graph, v, activation[v]);
    shown->has[v] = true;
    shown->value[v] = activation[v];
  }
}

// Put a run's activations beside the nodes, touching only those that differ from what is on screen.
static void display(AvGraph *graph, Shown *shown, const double *activation, int size) {
  for (int v = 0; v < size; v++) {
    if (!shown->has[v] || shown->value[v] != activation[v]) {
      av_graph_set_value(graph, v, activation[v]);
      shown->has[v] = true;
      shown->value[v] = activation[v];
    }
  }
}

// A share as a whole percentage, rounded half away from zero.
static int percent(double share) {
  const double scaled = share * 100.0;
  return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
}

typedef struct {
  const double *clean;
  const double *corrupted;
  const double *corrupted_input;
} Runs;

// Re-run the corrupted input with these units held at their clean values; record the share restored.
static int patch_and_measure(const Network *network, AvGraph *graph, AvGrid *table, int row, const int *units, int count,
                             const Runs *runs, Shown *shown) {
  Patch patch = {{0}, {0}};
  for (int k = 0; k < count; k++) {
    const int v = units[k];
    av_graph_mark_node(graph, v, "pivot");
    const int held = av_ints_index(&patch.units, v);
    if (held >= 0) {
      patch.values.items[held] = runs->clean[v];
    } else {
      av_push(&patch.units, v);
      av_push(&patch.values, runs->clean[v]);
    }
  }
  const double *patched = run_network(network, runs->corrupted_input, &patch);
  display(graph, shown, patched, network->size);
  const int out = network->output;
  av_grid_set_real(table, row, 2, patched[out]);
  const int restored = percent((patched[out] - runs->corrupted[out]) / (runs->clean[out] - runs->corrupted[out]));
  av_grid_set(table, row, 3, restored);
  for (int k = 0; k < count; k++) av_graph_mark_node(graph, units[k], "idle");
  display(graph, shown, runs->corrupted, network->size);
  return restored;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *graph = av_graph(t, "network", av_get(input, "network"), NULL);
  const Network network = new_network(graph);
  av_legend(t, "pivot", "Patched");
  const AvInts components = components_of(&network);
  const AvJson *groups = av_get(input, "together");
  const int ngroups = av_len(groups);
  const char **rows = AV_NEW(const char *, components.len + ngroups);
  for (int k = 0; k < components.len; k++) rows[k] = av_graph_label(graph, components.items[k]);
  for (int g = 0; g < ngroups; g++) {
    const AvJson *group = av_at(groups, g);
    const char *name = "";
    for (int k = 0; k < av_len(group); k++) {
      name = av_format("%s%s%s", name, k > 0 ? "+" : "", av_graph_label(graph, (int)av_at_int(group, k)));
    }
    rows[components.len + g] = name;
  }
  AvGrid *table = av_table(t, "patching", rows, components.len + ngroups,
                           ((const char *[]){"clean", "corrupted", "output", "restored %"}), 4);
  Shown shown = {AV_NEW(bool, network.size), AV_NEW(double, network.size)};
  const int out = network.output;

  const double *clean = run_network(&network, av_as_reals(av_get(input, "clean")), NULL);
  show_forward(&network, graph, &shown, clean);
  for (int k = 0; k < components.len; k++) av_grid_set_real(table, k, 0, clean[components.items[k]]);
  av_set(t, "clean output", av_real(clean[out]));

  av_note(t, "The corrupted input: only the activations that change are rewritten");
  const double *corrupted_input = av_as_reals(av_get(input, "corrupted"));
  const double *corrupted = run_network(&network, corrupted_input, NULL);
  display(graph, &shown, corrupted, network.size);
  for (int k = 0; k < components.len; k++) av_grid_set_real(table, k, 1, corrupted[components.items[k]]);
  av_set(t, "corrupted output", av_real(corrupted[out]));
  if (clean[out] == corrupted[out]) {
    av_note(t, "Both inputs give the same output: there is no difference for a patch to restore");
    return;
  }

  const Runs runs = {clean, corrupted, corrupted_input};
  int *single = AV_NEW(int, components.len + 1);
  for (int k = 0; k < components.len; k++) {
    single[k] = patch_and_measure(&network, graph, table, k, &components.items[k], 1, &runs, &shown);
  }
  int best = 0;
  for (int k = 0; k < components.len; k++) {
    if (single[k] > single[best]) best = k;
  }
  if (components.len > 0) {
    av_notef(t, "Patching %s alone restores %d%% of the clean output", rows[best], single[best]);
  }
  for (int g = 0; g < ngroups; g++) {
    const int row = components.len + g;
    const AvJson *group_json = av_at(groups, g);
    const int size = av_len(group_json);
    const int *group = av_as_ints(group_json);
    const int together = patch_and_measure(&network, graph, table, row, group, size, &runs, &shown);
    int apart = 0;
    for (int k = 0; k < size; k++) {
      for (int c = 0; c < components.len; c++) {
        if (components.items[c] == group[k]) apart += single[c];
      }
    }
    av_notef(t, "Patched together, %s restore %d%%; their single patches add up to %d%%", rows[row], together, apart);
  }
}

ALGOVIZ_TOPIC("machine-learning/activation-patching", run);
