// Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
// Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
// rule, and every rule an arrow to its conclusion.
class Rules {
 public:
  explicit Rules(const Json& input) {
    for (const Json& symbol : input["symbols"].as_array()) {
      names.push_back(symbol["label"].as_string());
    }
    for (const Json& rule : input["rules"].as_array()) {
      std::vector<int> premise;
      for (const Json& name : rule["if"].as_array()) {
        premise.push_back(index(name.as_string()));
      }
      premises.push_back(premise);
      conclusion.push_back(index(rule["then"].as_string()));
    }
    is_fact.assign(names.size(), false);
    for (const Json& name : input["facts"].as_array()) {
      facts.push_back(index(name.as_string()));
      is_fact[static_cast<std::size_t>(facts.back())] = true;
    }
    goal = index(input["goal"].as_string());
  }

  std::vector<std::string> names;
  std::vector<std::vector<int>> premises;
  std::vector<int> conclusion;
  std::vector<int> facts;
  std::vector<bool> is_fact;
  int goal = 0;

  int symbol_count() const { return static_cast<int>(names.size()); }
  int rule_count() const { return static_cast<int>(premises.size()); }
  const std::string& name(int symbol) const { return names[static_cast<std::size_t>(symbol)]; }

  // The graph node of a rule.
  int node(int rule) const { return symbol_count() + rule; }

  Json drawing(const Json& input) const {
    Json::Array nodes;
    Json::Array edges;
    for (const Json& s : input["symbols"].as_array()) {
      nodes.push_back(Json(Json::Object{{"label", s["label"].as_string()}, {"x", s["x"].as_double()},
                                        {"y", s["y"].as_double()}}));
    }
    int r = 0;
    for (const Json& rule : input["rules"].as_array()) {
      nodes.push_back(Json(Json::Object{{"label", "r" + std::to_string(r + 1)}, {"x", rule["x"].as_double()},
                                        {"y", rule["y"].as_double()}}));
      for (int p : premises[static_cast<std::size_t>(r)]) {
        edges.push_back(Json(Json::Array{p, node(r)}));
      }
      edges.push_back(Json(Json::Array{node(r), conclusion[static_cast<std::size_t>(r)]}));
      r++;
    }
    return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
  }

  // Mark the rules that derived a symbol, all the way down to the facts.
  void show_proof(TracedGraph& graph, int symbol, const std::vector<int>& used) const {
    graph.mark_node(symbol, "path");
    int r = used[static_cast<std::size_t>(symbol)];
    if (r == -1) {
      return;  // a fact
    }
    graph.mark_edge(node(r), symbol, "path");
    graph.mark_node(node(r), "path");
    for (int p : premises[static_cast<std::size_t>(r)]) {
      graph.mark_edge(p, node(r), "path");
      show_proof(graph, p, used);
    }
  }

 private:
  int index(const std::string& name) const {
    for (int i = 0; i < symbol_count(); i++) {
      if (names[static_cast<std::size_t>(i)] == name) {
        return i;
      }
    }
    return -1;
  }
};

// Fire every rule whose premises are all known, until the goal is derived or nothing new follows.
// Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
// true but not yet used.
bool forward_chaining(const Rules& rules, TracedGraph& graph, Tracer& t) {
  std::vector<int> count;
  for (const std::vector<int>& premise : rules.premises) {
    count.push_back(static_cast<int>(premise.size()));
  }
  for (int r = 0; r < rules.rule_count(); r++) {
    graph.set_value(rules.node(r), count[static_cast<std::size_t>(r)]);
  }
  std::vector<bool> known(rules.names.size(), false);
  std::vector<int> used(rules.names.size(), -1);  // the rule that first derived each symbol
  TracedQueue agenda = t.queue("agenda", "rules");
  for (int fact : rules.facts) {
    agenda.push(fact);
    graph.mark_node(fact, "frontier");
  }
  while (!agenda.empty()) {
    int p = agenda.pop();
    if (p == rules.goal) {
      known[static_cast<std::size_t>(p)] = true;
      t.note(rules.name(p) + " is on the agenda: the goal follows from the facts");
      rules.show_proof(graph, p, used);
      return true;
    }
    if (known[static_cast<std::size_t>(p)]) {
      continue;
    }
    known[static_cast<std::size_t>(p)] = true;
    graph.mark_node(p, "done");
    for (const int rule_node : graph.neighbors(p)) {
      int r = rule_node - rules.symbol_count();
      int& left = count[static_cast<std::size_t>(r)];
      left--;
      graph.set_value(rule_node, left);
      if (left == 0) {
        // Every premise is known: the rule fires and its conclusion joins the agenda.
        int q = rules.conclusion[static_cast<std::size_t>(r)];
        graph.mark_node(rule_node, "done");
        graph.mark_edge(rule_node, q, "done");
        if (used[static_cast<std::size_t>(q)] == -1 && !rules.is_fact[static_cast<std::size_t>(q)]) {
          used[static_cast<std::size_t>(q)] = r;
        }
        agenda.push(q);
        graph.mark_node(q, "frontier");
      }
    }
  }
  t.note("The agenda is empty and " + rules.name(rules.goal) + " was never derived: it does not follow");
  return false;
}

// Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
// every premise of that rule holds. A symbol already being proved further up is not tried again.
class BackwardChaining {
 public:
  BackwardChaining(const Rules& rules, TracedGraph& graph, Tracer& t)
      : rules_(rules),
        graph_(graph),
        t_(t),
        known_(rules.names.size(), false),
        open_(rules.names.size(), false),
        goals_(t.stack("goals", "rules")),
        used(rules.names.size(), -1) {
    for (int fact : rules.facts) {
      known_[static_cast<std::size_t>(fact)] = true;
      graph.mark_node(fact, "done");
    }
  }

  bool prove(int q) {
    if (known_[static_cast<std::size_t>(q)]) {
      return true;
    }
    if (open_[static_cast<std::size_t>(q)]) {
      t_.note(rules_.name(q) + " is already being proved further up: going round a loop proves nothing");
      return false;
    }
    t_.enter("prove", {{"goal", rules_.name(q)}});
    open_[static_cast<std::size_t>(q)] = true;
    goals_.push(q);
    graph_.mark_node(q, "active");
    for (int r = 0; r < rules_.rule_count(); r++) {
      if (rules_.conclusion[static_cast<std::size_t>(r)] != q) {
        continue;
      }
      graph_.inspect(rules_.node(r), q);
      graph_.mark_node(rules_.node(r), "frontier");
      bool holds = true;
      for (int p : rules_.premises[static_cast<std::size_t>(r)]) {
        if (!prove(p)) {
          holds = false;
          break;
        }
      }
      if (holds) {
        known_[static_cast<std::size_t>(q)] = true;
        used[static_cast<std::size_t>(q)] = r;
        graph_.mark_node(rules_.node(r), "done");
        graph_.mark_edge(rules_.node(r), q, "done");
        graph_.mark_node(q, "done");
        break;
      }
      graph_.mark_node(rules_.node(r), "rejected");
    }
    if (!known_[static_cast<std::size_t>(q)]) {
      graph_.mark_node(q, "rejected");
    }
    goals_.pop();
    open_[static_cast<std::size_t>(q)] = false;
    t_.exit();
    return known_[static_cast<std::size_t>(q)];
  }

 private:
  const Rules& rules_;
  TracedGraph& graph_;
  Tracer& t_;
  std::vector<bool> known_;
  std::vector<bool> open_;  // symbols on the stack of goals
  TracedStack goals_;

 public:
  std::vector<int> used;  // the rule that proved each symbol
};

// Whether the goal follows from the facts and rules, by the method the input names.
bool solve(const Json& input, Tracer& t) {
  Rules rules(input);
  TracedGraph graph = t.graph("rules", rules.drawing(input));
  graph.mark_node(rules.goal, "target");
  if (input["method"].as_string() == "forward") {
    return forward_chaining(rules, graph, t);
  }
  BackwardChaining backward(rules, graph, t);
  if (backward.prove(rules.goal)) {
    t.note(rules.name(rules.goal) + " is proved: the goal follows from the facts");
    rules.show_proof(graph, rules.goal, backward.used);
    return true;
  }
  t.note("Every rule for " + rules.name(rules.goal) + " failed: it does not follow");
  return false;
}

void run(const Json& input, Tracer& t) { solve(input, t); }

ALGOVIZ_TOPIC("game-search/forward-chaining", run)

}  // namespace
