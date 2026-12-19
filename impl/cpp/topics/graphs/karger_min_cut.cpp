// Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
// lightest cut found over many independent runs.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The total weight of the edges with one end on each side.
int cut_weight(const std::vector<Edge>& edges, const std::vector<bool>& side) {
  int total = 0;
  for (const Edge& e : edges) {
    if (side[e.u] != side[e.v]) total += static_cast<int>(e.weight);
  }
  return total;
}

// The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side).
int true_minimum(const TracedGraph& g) {
  const int n = g.size();
  int best = -1;
  for (int mask = 1; mask < (1 << (n - 1)); mask++) {
    std::vector<bool> side(n, false);
    for (int u = 1; u < n; u++) side[u] = ((mask >> (u - 1)) & 1) == 1;
    const int weight = cut_weight(g.edges(), side);
    if (best == -1 || weight < best) best = weight;
  }
  return best;
}

// One run: while more than two groups remain, pick an edge between two groups at random, with probability
// in proportion to its weight, and merge its groups. Returns the group of each node at the end.
std::vector<int> contract(TracedGraph& g, Prng& prng, Tracer& t) {
  const std::vector<Edge> edges = g.edges();
  const int n = g.size();
  std::vector<int> group(n);  // every node starts as a group of its own
  for (int u = 0; u < n; u++) group[u] = u;
  std::vector<bool> inside(edges.size(), false);  // whether the edge now joins two nodes of one group
  int groups = n;
  while (groups > 2) {
    int total = 0;
    for (const Edge& e : edges) {
      if (group[e.u] != group[e.v]) total += static_cast<int>(e.weight);
    }
    if (total == 0) break;  // the graph is not connected: the groups left are already cut apart by nothing
    int pick = prng.next_int(total);  // a point along the crossing edges laid end to end
    int chosen = -1;
    for (int k = 0; k < static_cast<int>(edges.size()); k++) {
      const Edge& e = edges[k];
      if (group[e.u] != group[e.v]) {
        if (pick < static_cast<int>(e.weight)) {
          chosen = k;
          break;
        }
        pick -= static_cast<int>(e.weight);
      }
    }
    const int u = edges[chosen].u;
    const int v = edges[chosen].v;
    const int keep = group[u];
    const int gone = group[v];
    g.mark_edge(u, v, "tree");
    inside[chosen] = true;
    for (int x = 0; x < n; x++) {
      if (group[x] == gone) group[x] = keep;
    }
    groups--;
    t.set("groups", groups);
    for (int k = 0; k < static_cast<int>(edges.size()); k++) {
      if (!inside[k] && group[edges[k].u] == group[edges[k].v]) {
        inside[k] = true;
        g.mark_edge(edges[k].u, edges[k].v, "rejected");  // a loop on the merged group: it can never be cut
      }
    }
  }
  return group;
}

// Colour the two groups and the edges between them.
void show_cut(TracedGraph& g, const std::vector<int>& group) {
  for (int u = 0; u < g.size(); u++) g.mark_node(u, group[u] == group[0] ? "active" : "done");
  for (const Edge& e : g.edges()) {
    if (group[e.u] != group[e.v]) g.mark_edge(e.u, e.v, "target");
  }
}

void clear(TracedGraph& g) {
  for (int u = 0; u < g.size(); u++) g.mark_node(u, "idle");
  for (const Edge& e : g.edges()) g.mark_edge(e.u, e.v, "idle");
}

// Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step.
int karger(TracedGraph& g, int runs, int shown, Prng& prng, Tracer& t) {
  const int n = g.size();
  const int minimum = true_minimum(g);
  TracedPlot chart = t.plot("cuts", {"cut found", "best so far"}, "run", "cut weight", PlotOptions{.steps = {"best so far"}});
  chart.reference("minimum cut", minimum);
  int best = -1;
  std::vector<int> best_group;
  int hits = 0;
  for (int run = 1; run <= runs; run++) {
    const bool quiet = run > shown;
    if (run == shown + 1) {
      t.note("Skipping ahead: the other " + std::to_string(runs - shown) + " runs are shown only on the chart");
    }
    if (quiet) t.pause();
    t.set("run", run);
    if (run > 1) clear(g);
    const std::vector<int> group = contract(g, prng, t);
    std::vector<bool> side(n);
    for (int u = 0; u < n; u++) side[u] = group[u] == group[0];
    const int cut = cut_weight(g.edges(), side);
    show_cut(g, group);
    t.resume();
    if (!quiet) {
      t.note("Run " + std::to_string(run) + ": two groups remain, and the edges between them weigh " + std::to_string(cut));
    }
    if (cut == minimum) hits++;
    if (best == -1 || cut < best) {
      best = cut;
      best_group = group;
    }
    chart.add("cut found", run, cut);
    chart.add("best so far", run, best);
  }
  if (runs > shown) {
    clear(g);
    show_cut(g, best_group);
  }
  t.set("best cut", best);
  t.set("runs that found the minimum", hits);
  const std::string pairs = std::to_string(n * (n - 1) / 2);
  t.note(std::to_string(hits) + " of " + std::to_string(runs) + " runs found a cut of weight " + std::to_string(minimum) +
         ", the minimum. For " + std::to_string(n) + " nodes the theory promises at least 1 run in " + pairs + ": " +
         pairs + " runs all miss with probability below 1/e, and " + pairs + " times ln n runs below 1/n");
  return best;
}

void run(const Json& input, Tracer& t) {
  t.legend("tree", "Contracted");
  t.legend("rejected", "Inside a group");
  t.legend("target", "Cut edge");
  t.legend("active", "Side of the first node");
  t.legend("done", "Other side");
  TracedGraph g = t.graph("g", input["graph"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  karger(g, static_cast<int>(input["runs"].as_int()), static_cast<int>(input["shown"].as_int()), prng, t);
}

ALGOVIZ_TOPIC("graphs/karger-min-cut", run)

}  // namespace
