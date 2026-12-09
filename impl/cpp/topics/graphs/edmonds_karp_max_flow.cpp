// Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kFlow = 0;  // the two rows of the table
constexpr int kCapacity = 1;

std::vector<std::string> edge_names(const TracedGraph& g) {
  std::vector<std::string> names;
  for (const Edge& edge : g.edges()) {
    names.push_back(g.label(edge.u) + "→" + g.label(edge.v));
  }
  return names;
}

// A directed graph whose edge weights are capacities, and the flow currently on each edge.
struct FlowNetwork {
  TracedGraph& g;
  TracedGrid table;
  std::vector<int> tail;
  std::vector<int> head;
  std::vector<int> capacity;
  std::vector<int> flow;
  std::vector<std::vector<int>> touching;  // the edges into and out of each node

  FlowNetwork(TracedGraph& graph, Tracer& t)
      : g(graph), table(t.table("edges", {"flow", "limit"}, edge_names(graph))), touching(graph.size()) {
    for (const Edge& edge : g.edges()) {
      tail.push_back(edge.u);
      head.push_back(edge.v);
      capacity.push_back(static_cast<int>(edge.weight));
      flow.push_back(0);
    }
    for (int k = 0; k < static_cast<int>(capacity.size()); k++) {
      table.set(kCapacity, k, capacity[k]);
      table.set(kFlow, k, 0);
      g.label_edge(tail[k], head[k], "0/" + std::to_string(capacity[k]));
      touching[tail[k]].push_back(k);
      touching[head[k]].push_back(k);
    }
  }

  int other_end(int k, int u) const { return tail[k] == u ? head[k] : tail[k]; }

  // How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
  int room(int k, int u) const { return tail[k] == u ? capacity[k] - flow[k] : flow[k]; }

  // Breadth-first search using only edges with room.
  // Returns, for every node reached, the edge it was reached by (-1 for the source and for
  // nodes not reached). The search stops as soon as it reaches the sink.
  std::vector<int> search(int source, int sink) {
    std::vector<int> via(g.size(), -1);
    std::vector<int> queue{source};
    for (std::size_t next = 0; next < queue.size(); next++) {
      int u = queue[next];
      for (int k : touching[u]) {
        int v = other_end(k, u);
        if (room(k, u) > 0 && v != source && via[v] == -1) {
          g.inspect(tail[k], head[k]);
          via[v] = k;
          queue.push_back(v);
          if (v == sink) {
            return via;
          }
        }
      }
    }
    return via;
  }

  // Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.
  void push(int k, int u, int amount) {
    flow[k] += tail[k] == u ? amount : -amount;
    table.set(kFlow, k, flow[k]);
    g.label_edge(tail[k], head[k], std::to_string(flow[k]) + "/" + std::to_string(capacity[k]));
    if (flow[k] == capacity[k]) {
      g.mark_edge(tail[k], head[k], "rejected");  // full: no room left forwards
    } else if (flow[k] > 0) {
      g.mark_edge(tail[k], head[k], "visited");
    } else {
      g.mark_edge(tail[k], head[k], "idle");
    }
  }
};

struct Result {
  int total;                      // the value of a maximum flow
  std::vector<int> flow;          // the flow on each edge
  std::vector<bool> source_side;  // which nodes are on the source's side of a minimum cut
};

Result max_flow(TracedGraph& g, Tracer& t, int source, int sink) {
  FlowNetwork net(g, t);
  g.mark_node(sink, "target");
  int total = 0;
  t.set("total flow", 0);

  std::vector<int> via = net.search(source, sink);
  while (via[sink] != -1) {
    // Walk back from the sink to recover the path: each step is (edge, the node the flow leaves).
    std::vector<std::pair<int, int>> steps;
    int v = sink;
    while (v != source) {
      int u = net.other_end(via[v], v);
      steps.emplace_back(via[v], u);
      v = u;
    }
    std::reverse(steps.begin(), steps.end());

    int bottleneck = net.room(steps[0].first, steps[0].second);
    for (const auto& [k, u] : steps) {
      bottleneck = std::min(bottleneck, net.room(k, u));
    }
    for (const auto& [k, u] : steps) {
      g.mark_edge(net.tail[k], net.head[k], "path");
    }
    t.set("bottleneck", bottleneck);
    for (const auto& [k, u] : steps) {
      if (net.tail[k] != u) {
        t.note("The path runs backwards along " + g.label(net.tail[k]) + " → " + g.label(net.head[k]) + ": " +
               std::to_string(bottleneck) + " of that edge's flow is sent another way");
      }
      net.push(k, u, bottleneck);
    }
    total += bottleneck;
    t.set("total flow", total);
    via = net.search(source, sink);
  }

  t.note("The search no longer reaches the sink. What it did reach is the source's side of a minimum cut");
  std::vector<bool> source_side(g.size());
  for (int u = 0; u < g.size(); u++) {
    source_side[u] = u == source || via[u] != -1;
    if (source_side[u]) {
      g.mark_node(u, "visited");
    }
  }
  int cut = 0;
  for (int k = 0; k < static_cast<int>(net.capacity.size()); k++) {
    if (source_side[net.tail[k]] && !source_side[net.head[k]]) {
      g.mark_edge(net.tail[k], net.head[k], "target");
      cut += net.capacity[k];
    }
  }
  t.set("cut capacity", cut);
  return {total, net.flow, source_side};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  max_flow(g, t, static_cast<int>(input["source"].as_int()), static_cast<int>(input["sink"].as_int()));
}

ALGOVIZ_TOPIC("graphs/edmonds-karp-max-flow", run)

}  // namespace
