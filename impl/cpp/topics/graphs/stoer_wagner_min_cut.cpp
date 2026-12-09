// Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An undirected weighted graph whose nodes can be merged.
// Each surviving node stands for a group of the original nodes. `weight[a][b]` is the total
// weight of the edges between groups a and b, and one of those edges, `carrier[a][b]`, is shown
// with that total; any others between the two groups are ruled out.
struct Contraction {
  TracedGraph& g;
  std::vector<int> tail;
  std::vector<int> head;
  std::vector<int> original;
  std::vector<std::vector<int>> weight;
  std::vector<std::vector<int>> carrier;  // an edge between the two groups, or -1
  std::vector<std::vector<int>> members;
  std::vector<bool> alive;
  std::vector<bool> shown;     // whether the node has a number beside it
  std::vector<bool> absorbed;  // whether the edge is ruled out

  explicit Contraction(TracedGraph& graph)
      : g(graph),
        weight(graph.size(), std::vector<int>(graph.size(), 0)),
        carrier(graph.size(), std::vector<int>(graph.size(), -1)),
        alive(graph.size(), true),
        shown(graph.size(), false) {
    for (const Edge& edge : g.edges()) {
      tail.push_back(edge.u);
      head.push_back(edge.v);
      original.push_back(static_cast<int>(edge.weight));
    }
    for (int k = 0; k < static_cast<int>(original.size()); k++) {
      int u = tail[k];
      int v = head[k];
      weight[u][v] += original[k];
      weight[v][u] += original[k];
      carrier[u][v] = k;
      carrier[v][u] = k;
    }
    for (int u = 0; u < g.size(); u++) {
      members.push_back({u});
    }
    absorbed.assign(original.size(), false);
  }

  // Groups a and b are joined by this total weight: show it on the edge that carries it.
  void connect(int a, int b, int total) {
    weight[a][b] = total;
    weight[b][a] = total;
    int k = carrier[a][b];
    g.set_weight(tail[k], head[k], total);
  }

  // Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`.
  void merge(int keep, int gone) {
    int k = carrier[keep][gone];
    if (k != -1) {
      absorbed[k] = true;
      g.mark_edge(tail[k], head[k], "rejected");  // inside one group now: no cut can use it
    }
    for (int x = 0; x < g.size(); x++) {
      if (alive[x] && x != keep && x != gone && weight[gone][x] > 0) {
        if (carrier[keep][x] == -1) {
          carrier[keep][x] = carrier[gone][x];  // the edge out of `gone` carries on as it is
          carrier[x][keep] = carrier[gone][x];
          weight[keep][x] = weight[gone][x];
          weight[x][keep] = weight[gone][x];
        } else {
          connect(keep, x, weight[keep][x] + weight[gone][x]);
          int other = carrier[gone][x];
          absorbed[other] = true;
          g.mark_edge(tail[other], head[other], "rejected");  // its weight now counts on the other edge
        }
      }
    }
    alive[gone] = false;
    members[keep].insert(members[keep].end(), members[gone].begin(), members[gone].end());
    g.mark_node(gone, "rejected");
  }
};

std::string names(const TracedGraph& g, std::vector<int> group) {
  std::sort(group.begin(), group.end());
  std::string text = g.label(group[0]);
  for (std::size_t i = 1; i < group.size(); i++) {
    text += (i + 1 == group.size() ? " and " : ", ") + g.label(group[i]);
  }
  return text;
}

struct Phase {
  int before;  // the second last group added
  int last;    // the last group added
  int cut;     // the weight joining the last group to all the others: the cut of the phase
};

// Add the groups one at a time, always the one joined most heavily to those already added.
Phase phase(Contraction& net) {
  TracedGraph& g = net.g;
  const int n = g.size();
  std::vector<bool> added(n, false);
  std::vector<int> joined(n, 0);  // the weight joining each group to the groups added so far
  int remaining = static_cast<int>(std::count(net.alive.begin(), net.alive.end(), true));
  int current = static_cast<int>(std::find(net.alive.begin(), net.alive.end(), true) - net.alive.begin());
  int before = -1;
  while (true) {
    added[current] = true;
    remaining--;
    g.mark_node(current, "visited");
    if (remaining == 0) {
      break;
    }
    for (int x = 0; x < n; x++) {
      if (net.alive[x] && !added[x] && net.weight[current][x] > 0) {
        int k = net.carrier[current][x];
        g.inspect(net.tail[k], net.head[k]);
        joined[x] += net.weight[current][x];
        g.set_value(x, joined[x]);
        net.shown[x] = true;
      }
    }
    int best = -1;
    for (int x = 0; x < n; x++) {
      if (net.alive[x] && !added[x] && (best == -1 || joined[x] > joined[best])) {
        best = x;
      }
    }
    before = current;
    current = best;
  }
  g.mark_node(before, "pivot");
  g.mark_node(current, "target");
  return {before, current, joined[current]};
}

// Return the weight of a minimum cut and, for each node, whether it is on the first side of it.
std::pair<int, std::vector<bool>> min_cut(TracedGraph& g, Tracer& t) {
  Contraction net(g);
  const int n = g.size();
  int best = -1;
  std::vector<int> side;
  for (int number = 1; number < n; number++) {
    t.set("phase", number);
    if (number > 1) {
      for (int u = 0; u < n; u++) {  // wipe the last phase's marks and numbers
        if (net.alive[u]) {
          g.mark_node(u, "idle");
          if (net.shown[u]) {
            net.shown[u] = false;
            g.clear_value(u);
          }
        }
      }
    }
    Phase result = phase(net);
    t.set("cut of the phase", result.cut);
    t.note("Cut of the phase: " + names(g, net.members[result.last]) + " against the rest, weight " +
           std::to_string(result.cut));
    if (best == -1 || result.cut < best) {
      best = result.cut;
      side = net.members[result.last];
      t.set("best cut", best);
    }
    net.merge(result.before, result.last);
  }

  // Show the best cut on the original graph.
  std::vector<bool> on_side(n, false);
  for (int u : side) {
    on_side[u] = true;
  }
  for (int u = 0; u < n; u++) {
    if (net.shown[u]) {
      g.clear_value(u);
    }
    g.mark_node(u, on_side[u] ? "visited" : "idle");
  }
  for (int k = 0; k < static_cast<int>(net.original.size()); k++) {
    int u = net.tail[k];
    int v = net.head[k];
    if (static_cast<int>(g.weight(u, v)) != net.original[k]) {
      g.set_weight(u, v, net.original[k]);
    }
    if (on_side[u] != on_side[v]) {
      g.mark_edge(u, v, "target");
    } else if (net.absorbed[k]) {
      g.mark_edge(u, v, "idle");
    }
  }
  if (n > 1) {
    t.note("The lightest cut of any phase is a minimum cut: " + names(g, side) + " against the rest, weight " +
           std::to_string(best));
  }
  return {best, on_side};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  min_cut(g, t);
}

ALGOVIZ_TOPIC("graphs/stoer-wagner-min-cut", run)

}  // namespace
