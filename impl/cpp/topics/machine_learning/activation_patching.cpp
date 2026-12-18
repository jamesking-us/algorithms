// Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//
// The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
// component at a time, the corrupted run is repeated with that component's activation overwritten by its
// value from the clean run. How far the output moves back towards the clean output is that component's
// share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's activation into v.
//
// Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every other
// node adds up what its edges bring and applies ReLU, except the last node, the output, which only adds.
struct Network {
  int size;
  std::vector<std::vector<std::pair<int, double>>> incoming;
  std::vector<int> inputs;
  int output;

  explicit Network(const TracedGraph& graph)
      : size(graph.size()), incoming(static_cast<std::size_t>(graph.size())), output(graph.size() - 1) {
    for (const Edge& edge : graph.edges()) {
      incoming[static_cast<std::size_t>(edge.v)].emplace_back(edge.u, edge.weight);
    }
    for (int v = 0; v < size; v++) {
      if (incoming[static_cast<std::size_t>(v)].empty()) inputs.push_back(v);
    }
  }

  // The units that can be patched: everything between the inputs and the output.
  std::vector<int> components() const {
    std::vector<int> units;
    for (int v = 0; v < size; v++) {
      if (!incoming[static_cast<std::size_t>(v)].empty() && v != output) units.push_back(v);
    }
    return units;
  }

  // Every node's activation for the given input values. A patched node takes the given value instead.
  std::vector<double> run(const std::vector<double>& values, const std::map<int, double>& patch) const {
    std::vector<double> activation(static_cast<std::size_t>(size), 0.0);
    for (std::size_t k = 0; k < inputs.size(); k++) activation[static_cast<std::size_t>(inputs[k])] = values[k];
    for (int v = 0; v < size; v++) {
      const std::size_t at = static_cast<std::size_t>(v);
      const auto held = patch.find(v);
      if (held != patch.end()) {
        activation[at] = held->second;
      } else if (!incoming[at].empty()) {
        double total = 0.0;
        for (const auto& [u, weight] : incoming[at]) total += weight * activation[static_cast<std::size_t>(u)];
        activation[at] = v == output || total > 0.0 ? total : 0.0;
      }
    }
    return activation;
  }
};

using Shown = std::vector<std::optional<double>>;

// Show a run node by node: each node's incoming edges light up, then its activation appears.
void show_forward(const Network& network, TracedGraph& graph, Shown& shown, const std::vector<double>& activation) {
  for (int v = 0; v < network.size; v++) {
    const std::size_t at = static_cast<std::size_t>(v);
    for (const auto& [u, weight] : network.incoming[at]) {
      (void)weight;
      graph.inspect(u, v);
    }
    graph.set_value(v, activation[at]);
    shown[at] = activation[at];
  }
}

// Put a run's activations beside the nodes, touching only those that differ from what is on screen.
void display(TracedGraph& graph, Shown& shown, const std::vector<double>& activation) {
  for (std::size_t v = 0; v < activation.size(); v++) {
    if (!shown[v].has_value() || *shown[v] != activation[v]) {
      graph.set_value(static_cast<int>(v), activation[v]);
      shown[v] = activation[v];
    }
  }
}

// A share as a whole percentage, rounded half away from zero.
int percent(double share) {
  const double scaled = share * 100.0;
  return scaled >= 0.0 ? static_cast<int>(scaled + 0.5) : -static_cast<int>(-scaled + 0.5);
}

// Re-run the corrupted input with these units held at their clean values; record the share restored.
int patch_and_measure(const Network& network, TracedGraph& graph, TracedGrid& table, int row,
                      const std::vector<int>& units, const std::vector<double>& clean,
                      const std::vector<double>& corrupted, const std::vector<double>& corrupted_input,
                      Shown& shown) {
  std::map<int, double> patch;
  for (int v : units) {
    graph.mark_node(v, "pivot");
    patch[v] = clean[static_cast<std::size_t>(v)];
  }
  const std::vector<double> patched = network.run(corrupted_input, patch);
  display(graph, shown, patched);
  const std::size_t out = static_cast<std::size_t>(network.output);
  table.set_real(row, 2, patched[out]);
  const int restored = percent((patched[out] - corrupted[out]) / (clean[out] - corrupted[out]));
  table.set(row, 3, restored);
  for (int v : units) graph.mark_node(v, "idle");
  display(graph, shown, corrupted);
  return restored;
}

std::vector<double> numbers(const Json& list) {
  std::vector<double> values;
  for (const Json& x : list.as_array()) values.push_back(x.as_double());
  return values;
}

void run(const Json& input, Tracer& t) {
  TracedGraph graph = t.graph("network", input["network"]);
  const Network network(graph);
  t.legend("pivot", "Patched");
  const std::vector<int> components = network.components();
  std::vector<std::vector<int>> groups;
  for (const Json& group : input["together"].as_array()) groups.push_back(group.as_int_vector());
  std::vector<std::string> rows;
  for (int v : components) rows.push_back(graph.label(v));
  for (const std::vector<int>& group : groups) {
    std::string name;
    for (std::size_t k = 0; k < group.size(); k++) {
      if (k > 0) name += "+";
      name += graph.label(group[k]);
    }
    rows.push_back(name);
  }
  TracedGrid table = t.table("patching", rows, {"clean", "corrupted", "output", "restored %"});
  Shown shown(static_cast<std::size_t>(network.size));
  const std::size_t out = static_cast<std::size_t>(network.output);

  const std::vector<double> clean = network.run(numbers(input["clean"]), {});
  show_forward(network, graph, shown, clean);
  for (std::size_t k = 0; k < components.size(); k++) {
    table.set_real(static_cast<int>(k), 0, clean[static_cast<std::size_t>(components[k])]);
  }
  t.set("clean output", clean[out]);

  t.note("The corrupted input: only the activations that change are rewritten");
  const std::vector<double> corrupted_input = numbers(input["corrupted"]);
  const std::vector<double> corrupted = network.run(corrupted_input, {});
  display(graph, shown, corrupted);
  for (std::size_t k = 0; k < components.size(); k++) {
    table.set_real(static_cast<int>(k), 1, corrupted[static_cast<std::size_t>(components[k])]);
  }
  t.set("corrupted output", corrupted[out]);
  if (clean[out] == corrupted[out]) {
    t.note("Both inputs give the same output: there is no difference for a patch to restore");
    return;
  }

  std::vector<int> single;
  for (std::size_t k = 0; k < components.size(); k++) {
    single.push_back(patch_and_measure(network, graph, table, static_cast<int>(k), {components[k]}, clean,
                                       corrupted, corrupted_input, shown));
  }
  std::size_t best = 0;
  for (std::size_t k = 0; k < components.size(); k++) {
    if (single[k] > single[best]) best = k;
  }
  if (!components.empty()) {
    t.note("Patching " + rows[best] + " alone restores " + std::to_string(single[best]) + "% of the clean output");
  }
  for (std::size_t k = 0; k < groups.size(); k++) {
    const std::size_t row = components.size() + k;
    const int together = patch_and_measure(network, graph, table, static_cast<int>(row), groups[k], clean,
                                           corrupted, corrupted_input, shown);
    int apart = 0;
    for (int v : groups[k]) {
      for (std::size_t c = 0; c < components.size(); c++) {
        if (components[c] == v) apart += single[c];
      }
    }
    t.note("Patched together, " + rows[row] + " restore " + std::to_string(together) +
           "%; their single patches add up to " + std::to_string(apart) + "%");
  }
}

ALGOVIZ_TOPIC("machine-learning/activation-patching", run)

}  // namespace
