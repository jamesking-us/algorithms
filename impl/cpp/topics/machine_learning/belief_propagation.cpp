// Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
// by passing messages along its edges. A message from i to j says, for each value of j, how well that value
// fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
// loop the same updates are simply repeated, and the answer is an approximation.
#include <array>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Pair = std::array<double, 2>;  // a number for the value 0 and a number for the value 1
using Table = std::array<Pair, 2>;  // [value of first end][value of second end]

Pair normalised(const Pair& weights) {
  const double total = weights[0] + weights[1];
  return {weights[0] / total, weights[1] / total};
}

// A probability as text with two decimals, the same in every language.
std::string two_places(double p) {
  const int hundredths = static_cast<int>(p * 100.0 + 0.5);
  return std::to_string(hundredths / 100) + "." + std::to_string(hundredths / 10 % 10) + std::to_string(hundredths % 10);
}

// A probability rounded to three decimals, for showing.
double three_places(double p) { return static_cast<int>(p * 1000.0 + 0.5) / 1000.0; }

// A probability as text with three decimals and no leading zero, short enough for a table cell.
std::string cell_text(double p) {
  const int thousandths = static_cast<int>(p * 1000.0 + 0.5);
  if (thousandths >= 1000) {
    return "1";
  }
  return "." + std::to_string(thousandths / 100) + std::to_string(thousandths / 10 % 10) + std::to_string(thousandths % 10);
}

// Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
// edge giving a weight to each pair of values of its two ends. The probability of a full assignment
// is proportional to the product of all those weights.
class Model {
 public:
  Model(const Json& evidence_list, const Json& edges, TracedGraph& graph) : graph(graph) {
    for (const Json& pair : evidence_list.as_array()) {
      evidence.push_back({pair[0].as_double(), pair[1].as_double()});
    }
    count = static_cast<int>(evidence.size());
    incoming_.resize(evidence.size());
    // Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
    for (const Json& edge : edges.as_array()) {
      const int u = static_cast<int>(edge[0].as_int());
      const int v = static_cast<int>(edge[1].as_int());
      const Json& table = edge[2];
      ends_.push_back({u, v});
      table_.push_back({Pair{table[0][0].as_double(), table[0][1].as_double()},
                        Pair{table[1][0].as_double(), table[1][1].as_double()}});
      source.push_back(u);
      source.push_back(v);
      target.push_back(v);
      target.push_back(u);
    }
    message.assign(source.size(), Pair{0.5, 0.5});
    for (std::size_t m = 0; m < source.size(); m++) {
      incoming_[static_cast<std::size_t>(target[m])].push_back(static_cast<int>(m));
    }
  }

  // Message m worked out from the messages given. For each value of the receiver: sum, over
  // the sender's values, of the sender's evidence, times the edge's weight, times every message
  // the sender has received except the one from the receiver.
  Pair computed(int m, const std::vector<Pair>& messages) const {
    const std::size_t i = static_cast<std::size_t>(source[static_cast<std::size_t>(m)]);
    Pair result = {0.0, 0.0};
    for (std::size_t to_value = 0; to_value < 2; to_value++) {
      for (std::size_t from_value = 0; from_value < 2; from_value++) {
        double product = evidence[i][from_value] * compatibility(m, from_value, to_value);
        for (int other : incoming_[i]) {
          if (other != (m ^ 1)) {  // m ^ 1 is the message coming back along the same edge
            product *= messages[static_cast<std::size_t>(other)][from_value];
          }
        }
        result[to_value] += product;
      }
    }
    return normalised(result);
  }

  // A variable's marginal as the messages have it: its evidence times every incoming message.
  Pair belief(int i) const {
    Pair weights = evidence[static_cast<std::size_t>(i)];
    for (int m : incoming_[static_cast<std::size_t>(i)]) {
      weights[0] *= message[static_cast<std::size_t>(m)][0];
      weights[1] *= message[static_cast<std::size_t>(m)][1];
    }
    return normalised(weights);
  }

  // Compute one message from the current ones and show it on its edge.
  void send(int m) {
    const std::size_t at = static_cast<std::size_t>(m);
    message[at] = computed(m, message);
    graph.label_edge(source[at], target[at], two_places(message[at][1]));
  }

  void show_beliefs() {
    for (int i = 0; i < count; i++) {
      graph.set_value(i, three_places(belief(i)[1]));
    }
  }

  // Whether the graph is connected and has no loop: one edge fewer than it has variables.
  bool is_tree() const {
    if (static_cast<int>(ends_.size()) != count - 1) {
      return false;
    }
    std::vector<bool> reached(static_cast<std::size_t>(count), false);
    reached[0] = true;
    std::vector<int> stack{0};
    while (!stack.empty()) {
      const int i = stack.back();
      stack.pop_back();
      for (int m : incoming_[static_cast<std::size_t>(i)]) {
        const int from = source[static_cast<std::size_t>(m)];
        if (!reached[static_cast<std::size_t>(from)]) {
          reached[static_cast<std::size_t>(from)] = true;
          stack.push_back(from);
        }
      }
    }
    for (bool seen : reached) {
      if (!seen) {
        return false;
      }
    }
    return true;
  }

  // The first sweep: every variable below i sends towards i, then i sends towards the root.
  // `towards` is the message i sends upwards, or -1 at the root.
  void collect(int i, int towards) {
    for (int m : incoming_[static_cast<std::size_t>(i)]) {
      if (towards == -1 || m != (towards ^ 1)) {  // not the message from above
        collect(source[static_cast<std::size_t>(m)], m);
      }
    }
    if (towards != -1) {
      send(towards);
      graph.mark_edge(source[static_cast<std::size_t>(towards)], target[static_cast<std::size_t>(towards)], "path");
    }
  }

  // The second sweep: i sends to every variable below it, and they pass it on downwards.
  // `towards` is the message i sent upwards in the first sweep, or -1 at the root.
  void distribute(int i, int towards) {
    for (int m : incoming_[static_cast<std::size_t>(i)]) {
      if (towards == -1 || m != (towards ^ 1)) {
        const int down = m ^ 1;  // the answer to the message that came up this edge
        send(down);
        graph.mark_edge(i, target[static_cast<std::size_t>(down)], "path");
        distribute(target[static_cast<std::size_t>(down)], m);
      }
    }
  }

  // The true probability that each variable is 1, by adding up all 2^n assignments.
  std::vector<double> exact() const {
    double total = 0.0;
    std::vector<double> ones(static_cast<std::size_t>(count), 0.0);
    for (int assignment = 0; assignment < (1 << count); assignment++) {
      double weight = 1.0;
      for (int i = 0; i < count; i++) {
        weight *= evidence[static_cast<std::size_t>(i)][static_cast<std::size_t>((assignment >> i) & 1)];
      }
      for (std::size_t e = 0; e < ends_.size(); e++) {
        const std::size_t first = static_cast<std::size_t>((assignment >> ends_[e][0]) & 1);
        const std::size_t second = static_cast<std::size_t>((assignment >> ends_[e][1]) & 1);
        weight *= table_[e][first][second];
      }
      total += weight;
      for (int i = 0; i < count; i++) {
        if (((assignment >> i) & 1) == 1) {
          ones[static_cast<std::size_t>(i)] += weight;
        }
      }
    }
    for (double& one : ones) {
      one = one / total;
    }
    return ones;
  }

  TracedGraph& graph;
  std::vector<Pair> evidence;
  int count = 0;
  std::vector<int> source;
  std::vector<int> target;
  std::vector<Pair> message;

 private:
  std::vector<std::array<int, 2>> ends_;
  std::vector<Table> table_;
  std::vector<std::vector<int>> incoming_;  // the messages that arrive at each variable

  // The edge's weight for the sender of message m having one value and the receiver another.
  double compatibility(int m, std::size_t from_value, std::size_t to_value) const {
    const Table& table = table_[static_cast<std::size_t>(m / 2)];
    return m % 2 == 0 ? table[from_value][to_value] : table[to_value][from_value];
  }
};

// Repeat the message update on every edge, all messages at once from the round before, until
// no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled.
int loopy(Model& model, int max_rounds, double tolerance, int watch, double truth, Tracer& t) {
  TracedPlot chart = t.plot("belief", {"loopy belief", "exact"}, "round", "P(" + model.graph.label(watch) + " = 1)");
  chart.add("loopy belief", 0, model.belief(watch)[1]);
  chart.add("exact", 0, truth);
  for (int round = 1; round <= max_rounds; round++) {
    t.set("round", round);
    std::vector<Pair> fresh;
    for (std::size_t m = 0; m < model.message.size(); m++) {
      fresh.push_back(model.computed(static_cast<int>(m), model.message));
    }
    double change = 0.0;
    for (std::size_t m = 0; m < fresh.size(); m++) {
      double moved = fresh[m][1] - model.message[m][1];
      if (moved < 0.0) {
        moved = -moved;
      }
      if (moved > change) {
        change = moved;
      }
      const std::string text = two_places(fresh[m][1]);
      if (round == 1 || text != two_places(model.message[m][1])) {
        model.graph.label_edge(model.source[m], model.target[m], text);
      }
    }
    model.message = fresh;
    model.show_beliefs();
    chart.add("loopy belief", round, model.belief(watch)[1]);
    chart.add("exact", round, truth);
    if (change < tolerance) {
      return round;
    }
  }
  return -1;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Message sent");
  t.legend("done", "Agrees with the exact answer");
  t.legend("target", "Differs from the exact answer");
  std::vector<std::string> names;
  for (const Json& variable : input["variables"].as_array()) {
    names.push_back(variable["label"].as_string());
  }
  Json::Array arcs;
  for (const Json& edge : input["edges"].as_array()) {
    arcs.push_back(Json(Json::Array{edge[0], edge[1]}));
    arcs.push_back(Json(Json::Array{edge[1], edge[0]}));
  }
  TracedGraph graph =
      t.graph("model", Json(Json::Object{{"directed", true}, {"nodes", input["variables"]}, {"edges", Json(arcs)}}));
  Model model(input["evidence"], input["edges"], graph);
  TracedGrid table = t.table("marginals", names, {"evidence", "belief", "exact"});
  for (int i = 0; i < model.count; i++) {
    table.set_text(i, 0, cell_text(normalised(model.evidence[static_cast<std::size_t>(i)])[1]));
  }
  const std::vector<double> truth = model.exact();
  std::string summary;
  if (model.is_tree()) {
    t.note("The graph is a tree. First sweep: every variable sends towards " + names[0] + ", leaves first");
    model.collect(0, -1);
    t.note("Second sweep: " + names[0] + " sends back out, and each variable passes it on");
    model.distribute(0, -1);
    model.show_beliefs();
    summary = "Two sweeps, one message each way on every edge";
  } else {
    t.note("The graph has a loop, so no order of sending finishes the job. Every edge starts with 0.50 each way and "
           "all messages are updated together, round after round");
    const int max_rounds = static_cast<int>(input["max_rounds"].as_int());
    const int watch = static_cast<int>(input["watch"].as_int());
    const int rounds =
        loopy(model, max_rounds, input["tolerance"].as_double(), watch, truth[static_cast<std::size_t>(watch)], t);
    summary = rounds != -1 ? "The messages settled after " + std::to_string(rounds) + " rounds"
                           : "The messages were still moving after " + std::to_string(max_rounds) + " rounds";
  }
  double worst = 0.0;
  for (int i = 0; i < model.count; i++) {
    const double belief = model.belief(i)[1];
    const double exact = truth[static_cast<std::size_t>(i)];
    table.set_text(i, 1, cell_text(belief));
    table.set_text(i, 2, cell_text(exact));
    const double gap = belief > exact ? belief - exact : exact - belief;
    table.mark(i, 1, gap < 0.0005 ? "done" : "target");
    if (gap > worst) {
      worst = gap;
    }
  }
  const std::string assignments = std::to_string(1 << model.count);
  if (worst < 0.0005) {
    t.note(summary + ". Every belief equals the marginal found by adding up all " + assignments + " assignments");
  } else if (worst < 0.01) {
    t.note(summary + ". Every belief is within 0.01 of the marginal found by adding up all " + assignments +
           " assignments: close, but not exact");
  } else {
    t.note(summary + ". The beliefs are off by up to " + two_places(worst) + " from the marginals found by adding up all " +
           assignments + " assignments");
  }
}

ALGOVIZ_TOPIC("machine-learning/belief-propagation", run)

}  // namespace
