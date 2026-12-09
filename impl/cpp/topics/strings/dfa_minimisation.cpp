// DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart.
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

// The letters of each arrow, in the order the arrows first appear.
using Arrows = std::vector<std::pair<std::pair<int, int>, std::string>>;

void add_letter(Arrows& arrows, int u, int v, char letter) {
  for (auto& [ends, letters] : arrows) {
    if (ends.first == u && ends.second == v) {
      letters += letter;
      return;
    }
  }
  arrows.push_back({{u, v}, std::string(1, letter)});
}

// A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
// since the drawing cannot show them.
Json drawing(const std::vector<std::string>& labels, const std::vector<std::pair<Json, Json>>& places, const Arrows& arrows) {
  Json::Array nodes;
  for (int s = 0; s < static_cast<int>(labels.size()); s++) {
    std::string loop;
    for (const auto& [ends, letters] : arrows) {
      if (ends.first == s && ends.second == s) loop = letters;
    }
    std::string label = labels[s] + (loop.empty() ? "" : " ↺" + loop);
    nodes.push_back(Json(Json::Object{{"label", label}, {"x", places[s].first}, {"y", places[s].second}}));
  }
  Json::Array edges;
  for (const auto& [ends, letters] : arrows) {
    if (ends.first != ends.second) edges.push_back(Json(Json::Array{ends.first, ends.second}));
  }
  return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

void label_arrows(TracedGraph& graph, const Arrows& arrows) {
  for (const auto& [ends, letters] : arrows) {
    if (ends.first != ends.second) {
      std::string shown;
      for (char c : letters) {
        if (!shown.empty()) shown += ",";
        shown += c;
      }
      graph.label_edge(ends.first, ends.second, shown);
    }
  }
}

// A complete DFA: from every state, one transition on every letter. State 0 is the start.
class Minimiser {
 public:
  Minimiser(const Json& input, Tracer& t) : t_(t) {
    for (const Json& place : input["nodes"].as_array()) places_.emplace_back(place[0], place[1]);
    int n = static_cast<int>(places_.size());
    accepting_.assign(n, false);
    for (const Json& s : input["accept"].as_array()) accepting_[static_cast<int>(s.as_int())] = true;
    std::set<char> letters_seen;
    for (const Json& edge : input["edges"].as_array()) {
      std::string letters = edge[2].as_string();
      letters_seen.insert(letters.begin(), letters.end());
    }
    alphabet_.assign(letters_seen.begin(), letters_seen.end());
    delta_.assign(n, std::vector<int>(alphabet_.size(), 0));  // delta[s][c]: where letter c leads from s
    Arrows arrows;
    for (const Json& edge : input["edges"].as_array()) {
      int u = static_cast<int>(edge[0].as_int());
      int v = static_cast<int>(edge[1].as_int());
      for (char letter : edge[2].as_string()) {
        add_letter(arrows, u, v, letter);
        delta_[u][index_of(letter)] = v;
      }
    }
    std::vector<std::string> labels;
    for (int s = 0; s < n; s++) labels.push_back(std::to_string(s));
    graph_ = std::make_unique<TracedGraph>(t.graph("dfa", drawing(labels, places_, arrows)));
    label_arrows(*graph_, arrows);
    for (int s = 0; s < n; s++) {
      if (accepting_[s]) graph_->mark_node(s, "target");
    }
    std::vector<std::string> columns = {"block"};
    for (char letter : alphabet_) columns.emplace_back(1, letter);
    table_ = std::make_unique<TracedGrid>(t.table("blocks", labels, columns));
  }

  // Only states that some input can reach matter: walk the transitions from the start.
  void find_reachable() {
    int n = static_cast<int>(delta_.size());
    std::vector<bool> seen(n, false);
    seen[0] = true;
    reachable_ = {0};
    for (std::size_t head = 0; head < reachable_.size(); head++) {
      int s = reachable_[head];
      for (int c = 0; c < letters(); c++) {
        int v = delta_[s][c];
        graph_->inspect(s, v);
        if (!seen[v]) {
          seen[v] = true;
          reachable_.push_back(v);
        }
      }
    }
    std::sort(reachable_.begin(), reachable_.end());
    for (int s = 0; s < n; s++) {
      if (!seen[s]) graph_->mark_node(s, "rejected");
    }
  }

  // Moore's algorithm. Returns the number of blocks in the final partition.
  int refine() {
    // Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
    std::map<std::vector<int>, int> number;
    for (int s : reachable_) {
      int block = number.emplace(std::vector<int>{accepting_[s] ? 1 : 0}, static_cast<int>(number.size())).first->second;
      table_->set(s, 0, block);
      graph_->set_value(s, block);
    }
    int count = static_cast<int>(number.size());
    t_.set("blocks", count);
    int rounds = 0;
    while (true) {
      rounds++;
      t_.set("round", rounds);
      // Where does each letter lead, block by block?
      for (int s : reachable_) {
        for (int c = 0; c < letters(); c++) {
          int v = delta_[s][c];
          graph_->inspect(s, v);
          int block = table_->get(v, 0);
          table_->set(s, 1 + c, block);
        }
      }
      // States stay together only if they agree on their own block and on every letter's.
      number.clear();
      for (int s : reachable_) {
        std::vector<int> signature;
        for (int col = 0; col < 1 + letters(); col++) {
          signature.push_back(table_->get(s, col));
        }
        int block = number.emplace(signature, static_cast<int>(number.size())).first->second;
        table_->set(s, 0, block);
        graph_->set_value(s, block);
      }
      int now = static_cast<int>(number.size());
      if (now == count) {
        t_.note("Round " + std::to_string(rounds) + " split no block: the " + std::to_string(count) + " blocks are final");
        return count;
      }
      t_.note("Round " + std::to_string(rounds) + " split " + std::to_string(count) + " blocks into " + std::to_string(now));
      count = now;
      t_.set("blocks", count);
    }
  }

  // One state per block, placed where its first state is, with the transitions of that state.
  void build_minimal(int count) {
    std::vector<int> first(count, -1);
    std::vector<std::string> members(count);
    for (int s : reachable_) {
      int block = table_->value(s, 0);
      members[block] += (members[block].empty() ? "" : ",") + std::to_string(s);
      if (first[block] < 0) first[block] = s;
    }
    Arrows arrows;
    for (int block = 0; block < count; block++) {
      for (int c = 0; c < letters(); c++) {
        int target = table_->value(delta_[first[block]][c], 0);
        add_letter(arrows, block, target, alphabet_[c]);
      }
    }
    std::vector<std::pair<Json, Json>> places;
    for (int s : first) places.push_back(places_[s]);
    TracedGraph minimal = t_.graph("minimal", drawing(members, places, arrows));
    label_arrows(minimal, arrows);
    for (int block = 0; block < count; block++) {
      if (accepting_[first[block]]) minimal.mark_node(block, "target");
    }
  }

 private:
  int letters() const { return static_cast<int>(alphabet_.size()); }

  int index_of(char letter) const {
    return static_cast<int>(std::find(alphabet_.begin(), alphabet_.end(), letter) - alphabet_.begin());
  }

  Tracer& t_;
  std::vector<std::pair<Json, Json>> places_;
  std::vector<bool> accepting_;
  std::vector<char> alphabet_;
  std::vector<std::vector<int>> delta_;
  std::unique_ptr<TracedGraph> graph_;
  std::unique_ptr<TracedGrid> table_;
  std::vector<int> reachable_;
};

void run(const Json& input, Tracer& t) {
  t.legend("target", "Accepting");
  t.legend("rejected", "Unreachable");
  Minimiser minimiser(input, t);
  minimiser.find_reachable();
  int count = minimiser.refine();
  minimiser.build_minimal(count);
}

ALGOVIZ_TOPIC("strings/dfa-minimisation", run)

}  // namespace
