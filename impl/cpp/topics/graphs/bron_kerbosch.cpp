// Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

bool contains(const std::vector<int>& set, int v) { return std::find(set.begin(), set.end(), v) != set.end(); }

// The recursive search. Sets of nodes are vectors in increasing node order.
class CliqueFinder {
 public:
  CliqueFinder(TracedGraph& g, Tracer& t, TracedText& found)
      : g_(g), t_(t), found_(found), adjacent_(g.size(), std::vector<bool>(g.size(), false)), shown_(g.size(), "idle") {
    for (const Edge& e : g.edges()) {
      adjacent_[e.u][e.v] = true;
      adjacent_[e.v][e.u] = true;
    }
  }

  const std::vector<std::vector<int>>& cliques() const { return cliques_; }

  // Report every maximal clique that contains all of R, some of P and none of X.
  //
  // R is a clique; P holds the nodes that could extend it and X those that could too but whose
  // cliques have all been reported already.
  void expand(const std::vector<int>& r, std::vector<int> p, std::vector<int> x) {
    t_.enter("expand", {{"R", names(r)}, {"P", names(p)}, {"X", names(x)}});
    if (p.empty() && x.empty()) {
      show(r, p, x, -1);
      cliques_.push_back(r);
      for (int v : r) {
        g_.mark_node(v, "done");
        shown_[v] = "done";
      }
      std::string text = "{";
      for (std::size_t i = 0; i < r.size(); ++i) {
        text += (i > 0 ? "," : "") + g_.label(r[i]);
      }
      found_.append(text + "} ");
    } else if (p.empty()) {
      show(r, p, x, -1);  // everything that could extend R is in X: these cliques were reported already
    } else {
      int pivot = choose_pivot(p, x);
      show(r, p, x, pivot);
      // Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
      std::vector<int> branches;
      for (int v : p) {
        if (!adjacent_[pivot][v]) {
          branches.push_back(v);
        }
      }
      for (int v : branches) {
        std::vector<int> next_r = r;
        next_r.push_back(v);
        std::sort(next_r.begin(), next_r.end());
        std::vector<int> next_p;
        for (int w : p) {
          if (adjacent_[v][w]) {
            next_p.push_back(w);
          }
        }
        std::vector<int> next_x;
        for (int w : x) {
          if (adjacent_[v][w]) {
            next_x.push_back(w);
          }
        }
        expand(next_r, next_p, next_x);
        p.erase(std::find(p.begin(), p.end(), v));
        x.push_back(v);
        std::sort(x.begin(), x.end());
        show(r, p, x, pivot);
      }
    }
    t_.exit();
  }

 private:
  // Colour the nodes of R, P and X and the pivot, changing only the marks that differ.
  void show(const std::vector<int>& r, const std::vector<int>& p, const std::vector<int>& x, int pivot) {
    for (int v = 0; v < g_.size(); ++v) {
      std::string state;
      if (v == pivot) {
        state = "pivot";
      } else if (contains(r, v)) {
        state = "path";
      } else if (contains(p, v)) {
        state = "frontier";
      } else if (contains(x, v)) {
        state = "rejected";
      } else {
        state = "idle";
      }
      if (shown_[v] != state) {
        shown_[v] = state;
        g_.mark_node(v, state);
      }
    }
  }

  std::string names(const std::vector<int>& nodes) const {
    std::string text = "{";
    for (std::size_t i = 0; i < nodes.size(); ++i) {
      text += (i > 0 ? ", " : "") + g_.label(nodes[i]);
    }
    return text + "}";
  }

  // The node of P or X with the most neighbours in P (the first in node order on a tie).
  int choose_pivot(const std::vector<int>& p, const std::vector<int>& x) const {
    std::vector<int> candidates = p;
    candidates.insert(candidates.end(), x.begin(), x.end());
    std::sort(candidates.begin(), candidates.end());
    int pivot = -1;
    int most = -1;
    for (int u : candidates) {
      int count = 0;
      for (int v : p) {
        if (adjacent_[u][v]) {
          count += 1;
        }
      }
      if (count > most) {
        pivot = u;
        most = count;
      }
    }
    return pivot;
  }

  TracedGraph& g_;
  Tracer& t_;
  TracedText& found_;
  std::vector<std::vector<bool>> adjacent_;
  std::vector<std::string> shown_;  // the mark each node has on screen
  std::vector<std::vector<int>> cliques_;
};

// Return every maximal clique, each as a list of nodes in increasing order, in the order they are found.
std::vector<std::vector<int>> maximal_cliques(TracedGraph& g, Tracer& t) {
  TracedText found = t.text("cliques", "");
  CliqueFinder finder(g, t, found);
  std::vector<int> all;
  for (int v = 0; v < g.size(); ++v) {
    all.push_back(v);
  }
  finder.expand({}, all, {});
  return finder.cliques();
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "In R (the clique)");
  t.legend("frontier", "In P (candidates)");
  t.legend("rejected", "In X (excluded)");
  t.legend("done", "Maximal clique");
  TracedGraph g = t.graph("g", input["graph"]);
  maximal_cliques(g, t);
}

ALGOVIZ_TOPIC("graphs/bron-kerbosch", run)

}  // namespace
