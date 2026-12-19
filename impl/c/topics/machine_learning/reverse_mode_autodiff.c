// Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//
// An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
// each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
// reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
// A node used twice receives two contributions, and they add.
#include "algoviz/topic.h"

// Each node's operands: the nodes with an edge into it, in input order.
static AvInts *operand_lists(const AvGraph *graph) {
  AvInts *operands = AV_NEW(AvInts, av_graph_size(graph));
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    av_push(&operands[edge.v], edge.u);
  }
  return operands;
}

// The value of one operation.
static double evaluate(const char *op, const double *args, int count) {
  if (strcmp(op, "add") == 0) {
    double total = 0.0;
    for (int k = 0; k < count; k++) total += args[k];
    return total;
  }
  if (strcmp(op, "mul") == 0) {
    double product = 1.0;
    for (int k = 0; k < count; k++) product *= args[k];
    return product;
  }
  if (strcmp(op, "tanh") == 0) return av_tanh(args[0]);
  return av_exp(args[0]);
}

// How fast one operation's result changes with its k-th operand, the others held still.
static double local_slope(const char *op, const double *args, int count, double value, int k) {
  if (strcmp(op, "add") == 0) return 1.0;
  if (strcmp(op, "mul") == 0) {
    double product = 1.0;  // the product of all the other operands
    for (int j = 0; j < count; j++) {
      if (j != k) product *= args[j];
    }
    return product;
  }
  if (strcmp(op, "tanh") == 0) return 1.0 - value * value;
  return value;  // exp is its own slope
}

// The node as a formula, such as "q = x + y".
static const char *describe(const AvGraph *graph, const char *op, int node, const AvInts *operands) {
  const char *text = av_format("%s = ", av_graph_label(graph, node));
  if (strcmp(op, "add") == 0 || strcmp(op, "mul") == 0) {
    for (int k = 0; k < operands->len; k++) {
      if (k > 0) text = av_format("%s%s", text, strcmp(op, "add") == 0 ? " + " : " * ");
      text = av_format("%s%s", text, av_graph_label(graph, operands->items[k]));
    }
    return text;
  }
  return av_format("%s%s(%s)", text, op, av_graph_label(graph, operands->items[0]));
}

static double *gather(const double *values, const AvInts *operands) {
  double *args = AV_NEW(double, operands->len + 1);
  for (int k = 0; k < operands->len; k++) args[k] = values[operands->items[k]];
  return args;
}

// Fill in every node's value. The nodes are listed in an order in which operands come first.
static double *forward(AvGraph *graph, const char *const *ops, const AvInts *operands, const double *inputs,
                       AvTracer *t) {
  double *values = AV_NEW(double, av_graph_size(graph));
  int next_input = 0;
  for (int node = 0; node < av_graph_size(graph); node++) {
    av_graph_mark_node(graph, node, "active");
    if (strcmp(ops[node], "input") == 0) {
      values[node] = inputs[next_input];
      next_input++;
    } else {
      av_note(t, describe(graph, ops[node], node, &operands[node]));
      for (int k = 0; k < operands[node].len; k++) av_graph_inspect(graph, operands[node].items[k], node);
      values[node] = evaluate(ops[node], gather(values, &operands[node]), operands[node].len);
    }
    av_graph_set_value(graph, node, values[node]);
    av_graph_mark_node(graph, node, "done");
  }
  return values;
}

// A number with at most three decimals, written out by hand so every language prints the same text.
static const char *brief(double x) {
  const long long scaled = (long long)((x >= 0.0 ? x : -x) * 1000.0 + 0.5);
  if (scaled == 0) return "0";
  const char *text = av_format("%lld", scaled / 1000);
  const long long fraction = scaled % 1000;
  if (fraction > 0) {
    char *digits = av_format("%03lld", fraction);
    int end = (int)strlen(digits);
    while (digits[end - 1] == '0') end--;
    digits[end] = '\0';
    text = av_format("%s.%s", text, digits);
  }
  return x < 0.0 ? av_format("-%s", text) : text;
}

// The derivative of the last node with respect to every node, in one sweep from the output back.
static double *backward(AvGraph *graph, const char *const *ops, const AvInts *operands, const double *values) {
  const int size = av_graph_size(graph);
  double *gradients = AV_NEW(double, size);
  bool *reached = AV_NEW(bool, size);
  const int output = size - 1;
  gradients[size - 1] = 1.0;  // the output changes one for one with itself
  reached[size - 1] = true;
  av_graph_set_value(graph, output, 1.0);
  for (int node = output; node >= 0; node--) {
    // Every node that uses this one has already been handled, so its gradient is complete.
    av_graph_mark_node(graph, node, "active");
    if (!reached[node]) av_graph_set_value(graph, node, 0.0);  // the output does not depend on this node at all
    const double *args = gather(values, &operands[node]);
    for (int k = 0; k < operands[node].len; k++) {
      const int u = operands[node].items[k];
      const double slope = local_slope(ops[node], args, operands[node].len, values[node], k);
      av_graph_label_edge(graph, u, node, brief(slope));
      gradients[u] += gradients[node] * slope;
      av_graph_set_value(graph, u, gradients[u]);
      if (!reached[u]) {
        av_graph_mark_node(graph, u, "frontier");
        reached[u] = true;
      }
    }
    av_graph_mark_node(graph, node, "done");
  }
  return gradients;
}

static void run(const AvJson *input, AvTracer *t) {
  const char **ops = av_as_strs(av_get(input, "ops"));
  const double *inputs = av_as_reals(av_get(input, "inputs"));
  av_legend(t, "frontier", "Gradient still collecting");
  AvGraph *value_graph = av_graph(t, "values", av_get(input, "graph"), NULL);
  const AvInts *operands = operand_lists(value_graph);
  const double *values = forward(value_graph, ops, operands, inputs, t);
  av_set(t, "output", av_real(values[av_graph_size(value_graph) - 1]));

  av_note(t, "Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge");
  AvGraph *gradient_graph = av_graph(t, "gradients", av_get(input, "graph"), NULL);
  const double *gradients = backward(gradient_graph, ops, operands, values);
  const int output = av_graph_size(gradient_graph) - 1;
  for (int node = 0; node < av_graph_size(gradient_graph); node++) {
    if (strcmp(ops[node], "input") == 0) {
      av_set(t, av_format("d%s/d%s", av_graph_label(gradient_graph, output), av_graph_label(gradient_graph, node)),
             av_real(gradients[node]));
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/reverse-mode-autodiff", run);
