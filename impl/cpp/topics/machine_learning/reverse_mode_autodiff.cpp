// Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//
// An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
// each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
// reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
// A node used twice receives two contributions, and they add.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Operands = std::vector<std::vector<int>>;

// Each node's operands: the nodes with an edge into it, in input order.
Operands operand_lists(const TracedGraph& graph) {
  Operands operands(static_cast<std::size_t>(graph.size()));
  for (const Edge& edge : graph.edges()) operands[static_cast<std::size_t>(edge.v)].push_back(edge.u);
  return operands;
}

// The value of one operation.
double evaluate(const std::string& op, const std::vector<double>& args) {
  if (op == "add") {
    double total = 0.0;
    for (double a : args) total += a;
    return total;
  }
  if (op == "mul") {
    double product = 1.0;
    for (double a : args) product *= a;
    return product;
  }
  if (op == "tanh") return fmath::tanh(args[0]);
  return fmath::exp(args[0]);
}

// How fast one operation's result changes with its k-th operand, the others held still.
double local_slope(const std::string& op, const std::vector<double>& args, double value, std::size_t k) {
  if (op == "add") return 1.0;
  if (op == "mul") {
    double product = 1.0;  // the product of all the other operands
    for (std::size_t j = 0; j < args.size(); j++) {
      if (j != k) product *= args[j];
    }
    return product;
  }
  if (op == "tanh") return 1.0 - value * value;
  return value;  // exp is its own slope
}

// The node as a formula, such as "q = x + y".
std::string describe(const TracedGraph& graph, const std::string& op, int node, const std::vector<int>& operands) {
  std::string text = graph.label(node) + " = ";
  if (op == "add" || op == "mul") {
    for (std::size_t k = 0; k < operands.size(); k++) {
      if (k > 0) text += op == "add" ? " + " : " * ";
      text += graph.label(operands[k]);
    }
    return text;
  }
  return text + op + "(" + graph.label(operands[0]) + ")";
}

std::vector<double> gather(const std::vector<double>& values, const std::vector<int>& operands) {
  std::vector<double> args;
  for (int u : operands) args.push_back(values[static_cast<std::size_t>(u)]);
  return args;
}

// Fill in every node's value. The nodes are listed in an order in which operands come first.
std::vector<double> forward(TracedGraph& graph, const std::vector<std::string>& ops, const Operands& operands,
                            const std::vector<double>& inputs, Tracer& t) {
  std::vector<double> values(static_cast<std::size_t>(graph.size()), 0.0);
  std::size_t next_input = 0;
  for (int node = 0; node < graph.size(); node++) {
    const std::size_t n = static_cast<std::size_t>(node);
    graph.mark_node(node, "active");
    if (ops[n] == "input") {
      values[n] = inputs[next_input];
      next_input++;
    } else {
      t.note(describe(graph, ops[n], node, operands[n]));
      for (int u : operands[n]) graph.inspect(u, node);
      values[n] = evaluate(ops[n], gather(values, operands[n]));
    }
    graph.set_value(node, values[n]);
    graph.mark_node(node, "done");
  }
  return values;
}

// A number with at most three decimals, written out by hand so every language prints the same text.
std::string brief(double x) {
  const long long scaled = static_cast<long long>((x >= 0.0 ? x : -x) * 1000.0 + 0.5);
  if (scaled == 0) return "0";
  std::string text = std::to_string(scaled / 1000);
  const long long fraction = scaled % 1000;
  if (fraction > 0) {
    std::string digits = std::to_string(1000 + fraction).substr(1);
    while (digits.back() == '0') digits.pop_back();
    text += "." + digits;
  }
  return x < 0.0 ? "-" + text : text;
}

// The derivative of the last node with respect to every node, in one sweep from the output back.
std::vector<double> backward(TracedGraph& graph, const std::vector<std::string>& ops, const Operands& operands,
                             const std::vector<double>& values) {
  const std::size_t size = static_cast<std::size_t>(graph.size());
  std::vector<double> gradients(size, 0.0);
  std::vector<bool> reached(size, false);
  const int output = graph.size() - 1;
  gradients[size - 1] = 1.0;  // the output changes one for one with itself
  reached[size - 1] = true;
  graph.set_value(output, 1.0);
  for (int node = output; node >= 0; node--) {
    const std::size_t n = static_cast<std::size_t>(node);
    // Every node that uses this one has already been handled, so its gradient is complete.
    graph.mark_node(node, "active");
    if (!reached[n]) graph.set_value(node, 0.0);  // the output does not depend on this node at all
    const std::vector<double> args = gather(values, operands[n]);
    for (std::size_t k = 0; k < operands[n].size(); k++) {
      const int u = operands[n][k];
      const std::size_t from = static_cast<std::size_t>(u);
      const double slope = local_slope(ops[n], args, values[n], k);
      graph.label_edge(u, node, brief(slope));
      gradients[from] += gradients[n] * slope;
      graph.set_value(u, gradients[from]);
      if (!reached[from]) {
        graph.mark_node(u, "frontier");
        reached[from] = true;
      }
    }
    graph.mark_node(node, "done");
  }
  return gradients;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> ops;
  for (const Json& op : input["ops"].as_array()) ops.push_back(op.as_string());
  std::vector<double> inputs;
  for (const Json& value : input["inputs"].as_array()) inputs.push_back(value.as_double());
  t.legend("frontier", "Gradient still collecting");
  TracedGraph value_graph = t.graph("values", input["graph"]);
  const Operands operands = operand_lists(value_graph);
  const std::vector<double> values = forward(value_graph, ops, operands, inputs, t);
  t.set("output", values[values.size() - 1]);

  t.note("Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge");
  TracedGraph gradient_graph = t.graph("gradients", input["graph"]);
  const std::vector<double> gradients = backward(gradient_graph, ops, operands, values);
  const int output = gradient_graph.size() - 1;
  for (int node = 0; node < gradient_graph.size(); node++) {
    const std::size_t n = static_cast<std::size_t>(node);
    if (ops[n] == "input") {
      t.set("d" + gradient_graph.label(output) + "/d" + gradient_graph.label(node), gradients[n]);
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/reverse-mode-autodiff", run)

}  // namespace
