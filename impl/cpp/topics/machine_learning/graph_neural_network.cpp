// Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//
// One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
// with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
// rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
// labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias.
struct Layer {
  double own;
  double neighbours;
  double bias;

  double update(double state, double message) const {
    return fmath::tanh(own * state + neighbours * message + bias);
  }
};

// Each node's neighbours, in input order, for the rounds that are not shown edge by edge.
std::vector<std::vector<int>> neighbour_lists(const TracedGraph& graph) {
  std::vector<std::vector<int>> lists(static_cast<std::size_t>(graph.size()));
  for (const Edge& edge : graph.edges()) {
    lists[static_cast<std::size_t>(edge.u)].push_back(edge.v);
    lists[static_cast<std::size_t>(edge.v)].push_back(edge.u);
  }
  return lists;
}

// One round. Every node reads the states of the round before; none sees a neighbour's new state.
std::vector<double> message_round(TracedGraph& graph, const std::vector<std::vector<int>>& adjacent,
                                  const Layer& layer, const std::vector<double>& states, bool detailed) {
  std::vector<double> fresh;
  for (int v = 0; v < graph.size(); v++) {
    const std::size_t at = static_cast<std::size_t>(v);
    double total = 0.0;
    if (detailed) {
      for (int u : graph.neighbors(v)) total += states[static_cast<std::size_t>(u)];
    } else {
      for (int u : adjacent[at]) total += states[static_cast<std::size_t>(u)];
    }
    const std::size_t count = adjacent[at].size();
    const double message = count > 0 ? total / static_cast<double>(count) : 0.0;
    fresh.push_back(layer.update(states[at], message));
  }
  return fresh;
}

// The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call.
int read_out(double state, double margin) {
  if (state > margin) return 0;
  if (state < -margin) return 1;
  return -1;
}

// Write every node's state beside it and colour the node by what the readout would say now.
void show(TracedGraph& graph, const std::vector<double>& states, std::vector<int>& shown, double margin) {
  for (int v = 0; v < graph.size(); v++) {
    const std::size_t at = static_cast<std::size_t>(v);
    graph.set_value(v, states[at]);
    const int label = read_out(states[at], margin);
    if (label != shown[at]) {
      graph.mark_node(v, label == 0 ? "done" : label == 1 ? "target" : "idle");
      shown[at] = label;
    }
  }
}

void run(const Json& input, Tracer& t) {
  TracedGraph graph = t.graph("graph", input["graph"]);
  const Json& weights = input["weights"];
  const Layer layer{weights["self"].as_double(), weights["neighbours"].as_double(), weights["bias"].as_double()};
  const double margin = input["margin"].as_double();
  std::vector<double> states;
  for (const Json& x : input["features"].as_array()) states.push_back(x.as_double());
  const std::vector<int> truth = input["truth"].as_int_vector();
  const std::vector<std::vector<int>> adjacent = neighbour_lists(graph);
  t.legend("done", "Class A");
  t.legend("target", "Class B");
  TracedPlot chart = t.plot("states", {"largest", "smallest"}, "round", "state");

  std::vector<int> shown(static_cast<std::size_t>(graph.size()), -1);
  t.set("round", 0);
  show(graph, states, shown, margin);
  chart.add("largest", 0, *std::max_element(states.begin(), states.end()));
  chart.add("smallest", 0, *std::min_element(states.begin(), states.end()));

  const int rounds = static_cast<int>(input["rounds"].as_int());
  const int detail = static_cast<int>(input["detail"].as_int());
  for (int r = 1; r <= rounds; r++) {
    t.set("round", r);
    states = message_round(graph, adjacent, layer, states, r <= detail);
    if (r == detail && rounds > detail) {
      t.note("Later rounds repeat exactly these steps: from here on only the new states are shown");
    }
    show(graph, states, shown, margin);
    const double high = *std::max_element(states.begin(), states.end());
    const double low = *std::min_element(states.begin(), states.end());
    chart.add("largest", r, high);
    chart.add("smallest", r, low);
    t.set("spread", high - low);
  }

  int correct = 0;
  int undecided = 0;
  for (std::size_t v = 0; v < states.size(); v++) {
    const int label = read_out(states[v], margin);
    if (label == -1) {
      undecided++;
    } else if (label == truth[v]) {
      correct++;
    }
  }
  t.set("correct", correct);
  t.set("undecided", undecided);
  const int wrong = graph.size() - correct - undecided;
  const std::string after = "After " + std::to_string(rounds) + " rounds ";
  if (undecided > 0) {
    t.note(after + std::to_string(undecided) + " nodes are still undecided: nothing has reached them, or it has faded");
  } else if (wrong > 0) {
    t.note(after + "the states are nearly equal and " + std::to_string(wrong) + " nodes carry the other community's label");
  } else {
    t.note(after + "every node carries its own community's label");
  }
}

ALGOVIZ_TOPIC("machine-learning/graph-neural-network", run)

}  // namespace
