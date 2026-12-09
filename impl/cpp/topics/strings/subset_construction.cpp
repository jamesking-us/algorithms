// Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in.
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::string set_name(const std::vector<int>& states) {
  std::string name = "{";
  for (std::size_t k = 0; k < states.size(); k++) {
    if (k > 0) name += ",";
    name += std::to_string(states[k]);
  }
  return name + "}";
}

// A, B, C, ... for the DFA's states, in the order they are found.
std::string state_name(int k) { return k < 26 ? std::string(1, static_cast<char>('A' + k)) : "S" + std::to_string(k); }

// An arrow of the NFA: where it leads, and its letters; no letters means ε.
struct Arrow {
  int to;
  std::string letters;
};

// The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
//
// Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
// on a letter leads to the set the NFA can reach by reading that letter from any of them.
class SubsetConstruction {
 public:
  SubsetConstruction(const Json& input, Tracer& t) : t_(t) {
    const Json::Array& positions = input["nodes"].as_array();
    int n = static_cast<int>(positions.size());
    start_ = static_cast<int>(input["start"].as_int());
    accepting_.assign(n, false);
    for (const Json& s : input["accept"].as_array()) accepting_[static_cast<int>(s.as_int())] = true;
    // The arrows out of each state, in input order.
    arrows_.resize(n);
    std::vector<std::string> loops(n);
    std::set<char> letters_seen;
    for (const Json& edge : input["edges"].as_array()) {
      int u = static_cast<int>(edge[0].as_int());
      int v = static_cast<int>(edge[1].as_int());
      std::string letters = edge[2].as_string();
      arrows_[u].push_back({v, letters});
      if (u == v) loops[u] += letters.empty() ? "ε" : letters;
      letters_seen.insert(letters.begin(), letters.end());
    }
    alphabet_.assign(letters_seen.begin(), letters_seen.end());

    // The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
    Json::Array nodes;
    for (int s = 0; s < n; s++) {
      std::string label = std::to_string(s) + (loops[s].empty() ? "" : " ↺" + loops[s]);
      nodes.push_back(Json(Json::Object{{"label", label}, {"x", positions[s][0]}, {"y", positions[s][1]}}));
    }
    Json::Array edges;
    for (const Json& edge : input["edges"].as_array()) {
      if (edge[0].as_int() != edge[1].as_int()) edges.push_back(Json(Json::Array{edge[0], edge[1]}));
    }
    nfa_ = std::make_unique<TracedGraph>(
        t.graph("nfa", Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}})));
    for (const Json& edge : input["edges"].as_array()) {
      int u = static_cast<int>(edge[0].as_int());
      int v = static_cast<int>(edge[1].as_int());
      if (u != v) {
        std::string letters = edge[2].as_string();
        std::string shown;
        for (char c : letters) {
          if (!shown.empty()) shown += ",";
          shown += c;
        }
        nfa_->label_edge(u, v, letters.empty() ? "ε" : shown);
      }
    }
    for (int s = 0; s < n; s++) {
      if (accepting_[s]) nfa_->mark_node(s, "target");
    }
    dfa_ = std::make_unique<TracedNodes>(t.nodes("dfa", "tree"));
  }

  void build() {
    nfa_->mark_node(start_, "frontier");
    state_for(closure({start_}));
    for (int s : sets_[0]) nfa_->mark_node(s, rest(s));
    // The states not yet processed are those from k on, in the order found.
    for (int k = 0; k < static_cast<int>(sets_.size()); k++) {
      std::vector<int> current = sets_[k];
      states_[k]->mark("active");
      for (int s : current) nfa_->mark_node(s, "active");
      for (char letter : alphabet_) {
        t_.set("letter", std::string(1, letter));
        std::vector<int> reached = closure(move(current, letter));
        if (!reached.empty()) {  // no arrow at all is left out, rather than leading to an empty set
          int target = state_for(reached);
          if (target == k) {
            loops_[k] += letter;
            states_[k]->note("↺" + loops_[k]);
          } else {
            states_[k]->set_child(std::string(1, letter), states_[target]);
          }
        }
        for (int s : reached) {
          bool in_current = std::find(current.begin(), current.end(), s) != current.end();
          nfa_->mark_node(s, in_current ? "active" : rest(s));
        }
      }
      for (int s : current) nfa_->mark_node(s, rest(s));
      states_[k]->mark("done");
    }
    t_.set("letter", Json());
    for (int k = 0; k < static_cast<int>(sets_.size()); k++) {
      if (std::any_of(sets_[k].begin(), sets_[k].end(), [&](int s) { return accepting_[s]; })) {
        states_[k]->mark("target");
      }
    }
  }

 private:
  // How an NFA state is drawn when it is not in play: accepting states stay marked.
  std::string rest(int s) const { return accepting_[s] ? "target" : "idle"; }

  // The NFA states one arrow labelled `letter` away from any of `states`.
  std::vector<int> move(const std::vector<int>& states, char letter) {
    std::vector<int> reached;
    for (int s : states) {
      for (const Arrow& arrow : arrows_[s]) {
        if (arrow.letters.find(letter) != std::string::npos) {
          nfa_->inspect(s, arrow.to);
          if (std::find(reached.begin(), reached.end(), arrow.to) == reached.end()) {
            reached.push_back(arrow.to);
            nfa_->mark_node(arrow.to, "frontier");
          }
        }
      }
    }
    return reached;
  }

  // `states` and every NFA state reachable from them along ε-arrows alone, in increasing order.
  std::vector<int> closure(const std::vector<int>& states) {
    std::vector<bool> inside(arrows_.size(), false);
    for (int s : states) inside[s] = true;
    std::vector<int> stack = states;
    while (!stack.empty()) {
      int s = stack.back();
      stack.pop_back();
      for (const Arrow& arrow : arrows_[s]) {
        if (arrow.letters.empty()) {
          nfa_->inspect(s, arrow.to);
          if (!inside[arrow.to]) {
            inside[arrow.to] = true;
            nfa_->mark_node(arrow.to, "frontier");
            stack.push_back(arrow.to);
          }
        }
      }
    }
    std::vector<int> result;
    for (int s = 0; s < static_cast<int>(inside.size()); s++) {
      if (inside[s]) result.push_back(s);
    }
    return result;
  }

  // The DFA state for a set of NFA states, made if the set has not been seen before.
  int state_for(const std::vector<int>& states) {
    std::string name = set_name(states);
    auto it = found_.find(name);
    if (it != found_.end()) return it->second;
    int k = static_cast<int>(sets_.size());
    sets_.push_back(states);
    found_[name] = k;
    states_.push_back(dfa_->create(k, state_name(k)));
    loops_.emplace_back();
    t_.set(state_name(k), name);
    states_[k]->mark("frontier");
    return k;
  }

  Tracer& t_;
  int start_ = 0;
  std::vector<bool> accepting_;
  std::vector<std::vector<Arrow>> arrows_;
  std::vector<char> alphabet_;
  std::unique_ptr<TracedGraph> nfa_;
  std::unique_ptr<TracedNodes> dfa_;
  std::vector<std::vector<int>> sets_;  // the NFA states of each DFA state
  std::map<std::string, int> found_;  // a set's name to its DFA state
  std::vector<TracedNode*> states_;
  std::vector<std::string> loops_;  // the letters on which each DFA state stays where it is
};

void run(const Json& input, Tracer& t) {
  t.legend("target", "Accepting");
  t.legend("done", "Processed");
  SubsetConstruction(input, t).build();
}

ALGOVIZ_TOPIC("strings/subset-construction", run)

}  // namespace
