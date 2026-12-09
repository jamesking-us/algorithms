// Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A bipartite graph whose first `left` nodes are the left side, and a matching in it.
// Every edge joins a left node to a right node. The matching starts empty.
class Matching {
 public:
  Matching(TracedGraph& g, Tracer& t, int left)
      : g_(g), t_(t), left_(left), adj_(left), mate_(g.size(), -1), layer_(g.size(), -1) {
    for (const Edge& edge : g.edges()) {
      adj_[std::min(edge.u, edge.v)].push_back(std::max(edge.u, edge.v));
    }
  }

  // The node each node is matched with, or -1 if it is free.
  const std::vector<int>& mate() const { return mate_; }

  // Run phases until no augmenting path is left. Returns the number of phases.
  int grow() {
    int phases = 0;
    t_.set("matched", 0);
    while (find_layers()) {
      phases++;
      t_.set("phase", phases);
      for (int u = 0; u < left_; u++) {
        if (mate_[u] == -1 && augment(u)) {
          g_.mark_node(u, "done");
          size_++;
          t_.set("matched", size_);
        }
      }
    }
    return phases;
  }

  // Say why the matching cannot grow. Returns the left nodes the last search reached.
  // If some left node is free, those nodes have fewer neighbours than there are of them.
  std::vector<int> explain() {
    std::vector<int> crowd;
    for (int u = 0; u < left_; u++) {
      if (layer_[u] != -1) {
        crowd.push_back(u);
      }
    }
    if (crowd.empty()) {
      if (2 * left_ == g_.size()) {
        t_.note("Every node is matched: the matching is perfect");
      } else {
        t_.note("Every left node is matched, so no larger matching exists");
      }
      return crowd;
    }
    std::vector<int> beside;
    for (int v = left_; v < g_.size(); v++) {
      if (layer_[v] != -1) {
        beside.push_back(v);
      }
    }
    for (int u : crowd) {
      g_.mark_node(u, "target");
    }
    t_.note("No free right node can be reached, so no larger matching exists. On the left, " + names(crowd) +
            " can be matched only with " + names(beside) + ": " + std::to_string(crowd.size()) + " into " +
            std::to_string(beside.size()) + " does not go");
    return crowd;
  }

 private:
  // Breadth-first search from every free left node at once.
  //
  // It goes right along edges outside the matching and comes back left along edges in it,
  // one layer at a time, and stops at the first layer that holds a free right node.
  // Returns whether there is one: if so, the layers contain every shortest augmenting path.
  bool find_layers() {
    const int n = g_.size();
    std::vector<bool> shown(n);
    for (int x = 0; x < n; x++) {
      shown[x] = layer_[x] != -1;
    }
    layer_.assign(n, -1);
    std::vector<int> frontier;
    for (int u = 0; u < left_; u++) {
      if (mate_[u] == -1) {
        layer_[u] = 0;
        g_.set_value(u, 0);
        frontier.push_back(u);
      }
    }

    bool found = false;
    int depth = 0;
    while (!frontier.empty() && !found) {
      std::vector<int> reached;  // the matched right nodes of the next layer
      for (int u : frontier) {
        for (int v : adj_[u]) {
          if (layer_[v] == -1) {
            g_.inspect(u, v);
            layer_[v] = depth + 1;
            g_.set_value(v, depth + 1);
            if (mate_[v] == -1) {
              found = true;
            } else {
              reached.push_back(v);
            }
          }
        }
      }
      frontier.clear();
      if (!found) {
        for (int v : reached) {
          int u = mate_[v];  // the only way on from a matched right node is back along its matched edge
          g_.inspect(v, u);
          layer_[u] = depth + 2;
          g_.set_value(u, depth + 2);
          frontier.push_back(u);
        }
      }
      depth += 2;
    }

    for (int x = 0; x < n; x++) {
      if (shown[x] && layer_[x] == -1) {
        g_.clear_value(x);
      }
    }
    return found;
  }

  // Take x out of the layers: no other path of this phase may pass through it.
  void use(int x) {
    layer_[x] = -1;
    g_.clear_value(x);
  }

  // Depth-first search from left node u for a free right node, gaining one layer at every step.
  //
  // On the way back, every edge of the path changes sides: u takes the right node it
  // stepped to, and that node's old partner has already taken another.
  bool augment(int u) {
    t_.enter("augment", {{"node", g_.label(u)}});
    for (int v : adj_[u]) {
      if (layer_[v] == layer_[u] + 1) {
        g_.mark_edge(u, v, "tree");
        int partner = mate_[v];
        if (partner == -1) {
          g_.mark_node(v, "done");  // a free right node: the path ends here
        }
        // A matched right node leads on only along its matched edge, and only to the next layer.
        if (partner == -1 || (layer_[partner] == layer_[v] + 1 && augment(partner))) {
          if (partner != -1) {
            g_.mark_edge(partner, v, "idle");  // no longer in the matching
          }
          mate_[u] = v;
          mate_[v] = u;
          g_.mark_edge(u, v, "path");
          use(v);
          use(u);
          t_.exit();
          return true;
        }
        g_.mark_edge(u, v, "idle");
        use(v);  // nothing beyond v: no later search needs to try it
      }
    }
    use(u);
    t_.exit();
    return false;
  }

  // The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none.
  std::string names(const std::vector<int>& nodes) const {
    if (nodes.empty()) {
      return "nothing";
    }
    std::string text = g_.label(nodes[0]);
    for (std::size_t k = 1; k < nodes.size(); k++) {
      text += (k + 1 == nodes.size() ? " and " : ", ") + g_.label(nodes[k]);
    }
    return text;
  }

  TracedGraph& g_;
  Tracer& t_;
  int left_;
  std::vector<std::vector<int>> adj_;  // the right nodes beside each left node
  std::vector<int> mate_;
  std::vector<int> layer_;  // the node's layer in this phase, or -1 if it has none or is used up
  int size_ = 0;
};

struct Result {
  std::vector<int> mate;   // each node's partner, or -1 if it has none
  int phases;              // how many phases it took
  std::vector<int> crowd;  // the left set that shows the matching is maximum
};

Result maximum_matching(TracedGraph& g, Tracer& t, int left) {
  Matching matching(g, t, left);
  int phases = matching.grow();
  std::vector<int> crowd = matching.explain();
  return {matching.mate(), phases, crowd};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  maximum_matching(g, t, static_cast<int>(input["left"].as_int()));
}

ALGOVIZ_TOPIC("graphs/hopcroft-karp-matching", run)

}  // namespace
