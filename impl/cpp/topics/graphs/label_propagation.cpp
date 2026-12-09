// Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int MAX_ROUNDS = 10;
// How the communities are coloured at the end.
const std::vector<std::string> COLOURS = {"done", "path", "visited", "pivot", "frontier", "target"};

// The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours.
std::vector<int> most_common(const TracedGraph& g, const std::vector<int>& label, int u) {
  std::vector<int> count(g.size(), 0);
  for (int v : g.neighbors(u)) {
    count[label[v]]++;
  }
  int best = *std::max_element(count.begin(), count.end());
  std::vector<int> labels;
  for (int l = 0; l < g.size(); ++l) {
    if (best > 0 && count[l] == best) {
      labels.push_back(l);
    }
  }
  return labels;
}

// Whether every node already carries one of the labels most common among its neighbours. Untraced.
bool settled(const TracedGraph& g, const std::vector<int>& label) {
  for (int u = 0; u < g.size(); ++u) {
    std::vector<int> count(g.size(), 0);
    for (const Edge& e : g.edges()) {
      if (e.u == u) {
        count[label[e.v]]++;
      } else if (e.v == u) {
        count[label[e.u]]++;
      }
    }
    int best = *std::max_element(count.begin(), count.end());
    if (best > 0 && count[label[u]] < best) {
      return false;
    }
  }
  return true;
}

// Give each community a colour, in order of its lowest-numbered node.
void colour_communities(TracedGraph& g, Tracer& t, const std::vector<int>& label) {
  std::vector<int> seen;
  for (int v = 0; v < g.size(); ++v) {
    if (std::find(seen.begin(), seen.end(), label[v]) == seen.end()) {
      seen.push_back(label[v]);
      if (seen.size() <= COLOURS.size()) {
        t.legend(COLOURS[seen.size() - 1], "Community " + std::to_string(seen.size()));
      }
    }
    std::size_t k = static_cast<std::size_t>(std::find(seen.begin(), seen.end(), label[v]) - seen.begin());
    if (k < COLOURS.size()) {
      g.mark_node(v, COLOURS[k]);
    }
  }
  t.set("communities", static_cast<int>(seen.size()));
}

// Return a community label for every node of an undirected graph: the number of the node it came from.
std::vector<int> label_propagation(TracedGraph& g, Tracer& t, Prng& prng) {
  const int n = g.size();
  std::vector<int> label(n);  // every node starts in a community of its own
  for (int v = 0; v < n; ++v) {
    label[v] = v;
    g.set_value(v, v);
  }
  std::vector<bool> inside(g.edges().size(), false);  // which edges are shown as joining two nodes of one community
  std::vector<int> order(n);
  for (int v = 0; v < n; ++v) {
    order[v] = v;
  }
  bool stable = false;
  for (int round = 1; round <= MAX_ROUNDS; ++round) {
    t.set("round", round);
    prng.shuffle(order);  // a fresh random order each round, so that no node always speaks last
    std::string names;
    for (std::size_t i = 0; i < order.size(); ++i) {
      if (i > 0) {
        names += " ";
      }
      names += g.label(order[i]);
    }
    t.set("order", names);
    for (int u : order) {
      g.mark_node(u, "active");
      std::vector<int> best = most_common(g, label, u);
      if (!best.empty()) {
        // A tie is settled at random.
        int choice = best.size() == 1 ? best[0] : best[prng.next_int(static_cast<int>(best.size()))];
        if (choice != label[u]) {
          label[u] = choice;
          g.set_value(u, choice);
        }
      }
      g.mark_node(u, "idle");
    }
    for (std::size_t k = 0; k < g.edges().size(); ++k) {
      const Edge& e = g.edges()[k];
      bool same = label[e.u] == label[e.v];
      if (inside[k] != same) {
        inside[k] = same;
        g.mark_edge(e.u, e.v, same ? "tree" : "idle");
      }
    }
    if (settled(g, label)) {
      t.note("After round " + std::to_string(round) + " every node has a label that most of its neighbours share: stop");
      stable = true;
      break;
    }
  }
  if (!stable) {
    t.note("Still not settled after " + std::to_string(MAX_ROUNDS) + " rounds: stop anyway");
  }
  colour_communities(g, t, label);
  return label;
}

void run(const Json& input, Tracer& t) {
  t.legend("tree", "Inside a community");
  TracedGraph g = t.graph("g", input["graph"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  label_propagation(g, t, prng);
}

ALGOVIZ_TOPIC("graphs/label-propagation", run)

}  // namespace
