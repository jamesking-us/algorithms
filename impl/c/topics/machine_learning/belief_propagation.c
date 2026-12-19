// Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
// by passing messages along its edges. A message from i to j says, for each value of j, how well that value
// fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
// loop the same updates are simply repeated, and the answer is an approximation.
#include "algoviz/topic.h"

typedef struct {
  double v[2];  // a number for the value 0 and a number for the value 1
} Pair;

typedef struct {
  Pair row[2];  // [value of first end][value of second end]
} Table;

typedef struct {
  int first, second;
} Ends;

static Pair normalised(Pair weights) {
  const double total = weights.v[0] + weights.v[1];
  return (Pair){{weights.v[0] / total, weights.v[1] / total}};
}

// A probability as text with two decimals, the same in every language.
static const char *two_places(double p) {
  const int hundredths = (int)(p * 100.0 + 0.5);
  return av_format("%d.%d%d", hundredths / 100, hundredths / 10 % 10, hundredths % 10);
}

// A probability rounded to three decimals, for showing.
static double three_places(double p) { return (int)(p * 1000.0 + 0.5) / 1000.0; }

// A probability as text with three decimals and no leading zero, short enough for a table cell.
static const char *cell_text(double p) {
  const int thousandths = (int)(p * 1000.0 + 0.5);
  if (thousandths >= 1000) {
    return "1";
  }
  return av_format(".%d%d%d", thousandths / 100, thousandths / 10 % 10, thousandths % 10);
}

// Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
// edge giving a weight to each pair of values of its two ends. The probability of a full assignment
// is proportional to the product of all those weights.
typedef struct {
  AvGraph *graph;
  Pair *evidence;
  int count;
  int edges;
  int *source;  // per message
  int *target;
  Pair *message;
  Ends *ends;        // per edge
  Table *table;      // per edge
  AvInts *incoming;  // the messages that arrive at each variable
} Model;

static Model new_model(const AvJson *evidence_list, const AvJson *edges, AvGraph *graph) {
  Model model = {0};
  model.graph = graph;
  model.count = av_len(evidence_list);
  model.evidence = AV_NEW(Pair, model.count);
  for (int i = 0; i < model.count; i++) {
    const AvJson *pair = av_at(evidence_list, i);
    model.evidence[i] = (Pair){{av_at_real(pair, 0), av_at_real(pair, 1)}};
  }
  model.incoming = AV_NEW(AvInts, model.count);
  // Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
  model.edges = av_len(edges);
  model.ends = AV_NEW(Ends, model.edges);
  model.table = AV_NEW(Table, model.edges);
  model.source = AV_NEW(int, 2 * model.edges);
  model.target = AV_NEW(int, 2 * model.edges);
  model.message = AV_NEW(Pair, 2 * model.edges);
  for (int e = 0; e < model.edges; e++) {
    const AvJson *edge = av_at(edges, e);
    const int u = (int)av_at_int(edge, 0);
    const int v = (int)av_at_int(edge, 1);
    const AvJson *table = av_at(edge, 2);
    model.ends[e] = (Ends){u, v};
    model.table[e] = (Table){{{{av_at_real(av_at(table, 0), 0), av_at_real(av_at(table, 0), 1)}},
                              {{av_at_real(av_at(table, 1), 0), av_at_real(av_at(table, 1), 1)}}}};
    model.source[2 * e] = u;
    model.source[2 * e + 1] = v;
    model.target[2 * e] = v;
    model.target[2 * e + 1] = u;
  }
  for (int m = 0; m < 2 * model.edges; m++) model.message[m] = (Pair){{0.5, 0.5}};
  for (int m = 0; m < 2 * model.edges; m++) av_push(&model.incoming[model.target[m]], m);
  return model;
}

// The edge's weight for the sender of message m having one value and the receiver another.
static double compatibility(const Model *model, int m, int from_value, int to_value) {
  const Table *table = &model->table[m / 2];
  return m % 2 == 0 ? table->row[from_value].v[to_value] : table->row[to_value].v[from_value];
}

// Message m worked out from the messages given. For each value of the receiver: sum, over
// the sender's values, of the sender's evidence, times the edge's weight, times every message
// the sender has received except the one from the receiver.
static Pair computed(const Model *model, int m, const Pair *messages) {
  const int i = model->source[m];
  Pair result = {{0.0, 0.0}};
  for (int to_value = 0; to_value < 2; to_value++) {
    for (int from_value = 0; from_value < 2; from_value++) {
      double product = model->evidence[i].v[from_value] * compatibility(model, m, from_value, to_value);
      for (int k = 0; k < model->incoming[i].len; k++) {
        const int other = model->incoming[i].items[k];
        if (other != (m ^ 1)) {  // m ^ 1 is the message coming back along the same edge
          product *= messages[other].v[from_value];
        }
      }
      result.v[to_value] += product;
    }
  }
  return normalised(result);
}

// A variable's marginal as the messages have it: its evidence times every incoming message.
static Pair belief(const Model *model, int i) {
  Pair weights = model->evidence[i];
  for (int k = 0; k < model->incoming[i].len; k++) {
    const int m = model->incoming[i].items[k];
    weights.v[0] *= model->message[m].v[0];
    weights.v[1] *= model->message[m].v[1];
  }
  return normalised(weights);
}

// Compute one message from the current ones and show it on its edge.
static void send_message(Model *model, int m) {
  model->message[m] = computed(model, m, model->message);
  av_graph_label_edge(model->graph, model->source[m], model->target[m], two_places(model->message[m].v[1]));
}

static void show_beliefs(Model *model) {
  for (int i = 0; i < model->count; i++) av_graph_set_value(model->graph, i, three_places(belief(model, i).v[1]));
}

// Whether the graph is connected and has no loop: one edge fewer than it has variables.
static bool is_tree(const Model *model) {
  if (model->edges != model->count - 1) {
    return false;
  }
  bool *reached = AV_NEW(bool, model->count);
  reached[0] = true;
  AvInts stack = {0};
  av_push(&stack, 0);
  while (stack.len > 0) {
    const int i = av_pop(&stack);
    for (int k = 0; k < model->incoming[i].len; k++) {
      const int from = model->source[model->incoming[i].items[k]];
      if (!reached[from]) {
        reached[from] = true;
        av_push(&stack, from);
      }
    }
  }
  for (int i = 0; i < model->count; i++) {
    if (!reached[i]) {
      return false;
    }
  }
  return true;
}

// The first sweep: every variable below i sends towards i, then i sends towards the root.
// `towards` is the message i sends upwards, or -1 at the root.
static void collect(Model *model, int i, int towards) {
  for (int k = 0; k < model->incoming[i].len; k++) {
    const int m = model->incoming[i].items[k];
    if (towards == -1 || m != (towards ^ 1)) {  // not the message from above
      collect(model, model->source[m], m);
    }
  }
  if (towards != -1) {
    send_message(model, towards);
    av_graph_mark_edge(model->graph, model->source[towards], model->target[towards], "path");
  }
}

// The second sweep: i sends to every variable below it, and they pass it on downwards.
// `towards` is the message i sent upwards in the first sweep, or -1 at the root.
static void distribute(Model *model, int i, int towards) {
  for (int k = 0; k < model->incoming[i].len; k++) {
    const int m = model->incoming[i].items[k];
    if (towards == -1 || m != (towards ^ 1)) {
      const int down = m ^ 1;  // the answer to the message that came up this edge
      send_message(model, down);
      av_graph_mark_edge(model->graph, i, model->target[down], "path");
      distribute(model, model->target[down], m);
    }
  }
}

// The true probability that each variable is 1, by adding up all 2^n assignments.
static double *exact(const Model *model) {
  double total = 0.0;
  double *ones = AV_NEW(double, model->count);
  for (int assignment = 0; assignment < (1 << model->count); assignment++) {
    double weight = 1.0;
    for (int i = 0; i < model->count; i++) weight *= model->evidence[i].v[(assignment >> i) & 1];
    for (int e = 0; e < model->edges; e++) {
      const int first = (assignment >> model->ends[e].first) & 1;
      const int second = (assignment >> model->ends[e].second) & 1;
      weight *= model->table[e].row[first].v[second];
    }
    total += weight;
    for (int i = 0; i < model->count; i++) {
      if (((assignment >> i) & 1) == 1) {
        ones[i] += weight;
      }
    }
  }
  for (int i = 0; i < model->count; i++) {
    ones[i] = ones[i] / total;
  }
  return ones;
}

// Repeat the message update on every edge, all messages at once from the round before, until
// no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled.
static int loopy(Model *model, int max_rounds, double tolerance, int watch, double truth, AvTracer *t) {
  AvPlot *chart = av_plot(t, "belief", ((const char *[]){"loopy belief", "exact"}), 2, "round",
                          av_format("P(%s = 1)", av_graph_label(model->graph, watch)));
  av_plot_add(chart, "loopy belief", 0, belief(model, watch).v[1]);
  av_plot_add(chart, "exact", 0, truth);
  const int messages = 2 * model->edges;
  for (int round = 1; round <= max_rounds; round++) {
    av_set(t, "round", av_int(round));
    Pair *fresh = AV_NEW(Pair, messages);
    for (int m = 0; m < messages; m++) fresh[m] = computed(model, m, model->message);
    double change = 0.0;
    for (int m = 0; m < messages; m++) {
      double moved = fresh[m].v[1] - model->message[m].v[1];
      if (moved < 0.0) {
        moved = -moved;
      }
      if (moved > change) {
        change = moved;
      }
      const char *text = two_places(fresh[m].v[1]);
      if (round == 1 || strcmp(text, two_places(model->message[m].v[1])) != 0) {
        av_graph_label_edge(model->graph, model->source[m], model->target[m], text);
      }
    }
    model->message = fresh;
    show_beliefs(model);
    av_plot_add(chart, "loopy belief", round, belief(model, watch).v[1]);
    av_plot_add(chart, "exact", round, truth);
    if (change < tolerance) {
      return round;
    }
  }
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Message sent");
  av_legend(t, "done", "Agrees with the exact answer");
  av_legend(t, "target", "Differs from the exact answer");
  const AvJson *variables = av_get(input, "variables");
  const int nvars = av_len(variables);
  const char **names = AV_NEW(const char *, nvars);
  for (int i = 0; i < nvars; i++) names[i] = av_get_str(av_at(variables, i), "label");
  const AvJson *edges = av_get(input, "edges");
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  av_json_put(spec, "nodes", av_json(variables));
  AvJson *arcs = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int e = 0; e < av_len(edges); e++) {
    const AvJson *edge = av_at(edges, e);
    AvJson *forth = av_json_push(arcs, av_json(av_json_array()));
    av_json_push(forth, av_json(av_at(edge, 0)));
    av_json_push(forth, av_json(av_at(edge, 1)));
    AvJson *back = av_json_push(arcs, av_json(av_json_array()));
    av_json_push(back, av_json(av_at(edge, 1)));
    av_json_push(back, av_json(av_at(edge, 0)));
  }
  AvGraph *graph = av_graph(t, "model", spec, NULL);
  Model model = new_model(av_get(input, "evidence"), edges, graph);
  AvGrid *table = av_table(t, "marginals", names, nvars, ((const char *[]){"evidence", "belief", "exact"}), 3);
  for (int i = 0; i < model.count; i++) {
    av_grid_set_text(table, i, 0, cell_text(normalised(model.evidence[i]).v[1]));
  }
  const double *truth = exact(&model);
  const char *summary;
  if (is_tree(&model)) {
    av_notef(t, "The graph is a tree. First sweep: every variable sends towards %s, leaves first", names[0]);
    collect(&model, 0, -1);
    av_notef(t, "Second sweep: %s sends back out, and each variable passes it on", names[0]);
    distribute(&model, 0, -1);
    show_beliefs(&model);
    summary = "Two sweeps, one message each way on every edge";
  } else {
    av_note(t, "The graph has a loop, so no order of sending finishes the job. Every edge starts with 0.50 each way and "
               "all messages are updated together, round after round");
    const int max_rounds = (int)av_get_int(input, "max_rounds");
    const int watch = (int)av_get_int(input, "watch");
    const int rounds = loopy(&model, max_rounds, av_get_real(input, "tolerance"), watch, truth[watch], t);
    summary = rounds != -1 ? av_format("The messages settled after %d rounds", rounds)
                           : av_format("The messages were still moving after %d rounds", max_rounds);
  }
  double worst = 0.0;
  for (int i = 0; i < model.count; i++) {
    const double b = belief(&model, i).v[1];
    const double e = truth[i];
    av_grid_set_text(table, i, 1, cell_text(b));
    av_grid_set_text(table, i, 2, cell_text(e));
    const double gap = b > e ? b - e : e - b;
    av_grid_mark(table, i, 1, gap < 0.0005 ? "done" : "target");
    if (gap > worst) {
      worst = gap;
    }
  }
  const int assignments = 1 << model.count;
  if (worst < 0.0005) {
    av_notef(t, "%s. Every belief equals the marginal found by adding up all %d assignments", summary, assignments);
  } else if (worst < 0.01) {
    av_notef(t, "%s. Every belief is within 0.01 of the marginal found by adding up all %d assignments: close, but not exact",
             summary, assignments);
  } else {
    av_notef(t, "%s. The beliefs are off by up to %s from the marginals found by adding up all %d assignments", summary,
             two_places(worst), assignments);
  }
}

ALGOVIZ_TOPIC("machine-learning/belief-propagation", run);
