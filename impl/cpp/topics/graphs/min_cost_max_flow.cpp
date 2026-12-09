// Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge.
struct CostNetwork {
  TracedGraph& g;
  std::vector<int> tail;
  std::vector<int> head;
  std::vector<int> cost;
  std::vector<int> capacity;
  std::vector<int> flow;

  CostNetwork(TracedGraph& graph, std::vector<int> capacities) : g(graph), capacity(std::move(capacities)) {
    for (const Edge& edge : g.edges()) {
      tail.push_back(edge.u);
      head.push_back(edge.v);
      cost.push_back(static_cast<int>(edge.weight));
      flow.push_back(0);
    }
    for (int k = 0; k < static_cast<int>(capacity.size()); k++) {
      g.label_edge(tail[k], head[k], "0/" + std::to_string(capacity[k]) + " $" + std::to_string(cost[k]));
    }
  }

  // Write flow/capacity and the cost on edge k, and colour it by how full it is.
  void show(int k) {
    g.label_edge(tail[k], head[k],
                 std::to_string(flow[k]) + "/" + std::to_string(capacity[k]) + " $" + std::to_string(cost[k]));
    if (flow[k] == capacity[k]) {
      g.mark_edge(tail[k], head[k], "rejected");  // full: no room left forwards
    } else if (flow[k] > 0) {
      g.mark_edge(tail[k], head[k], "visited");
    } else {
      g.mark_edge(tail[k], head[k], "idle");
    }
  }

  // Bellman-Ford from the source over every direction that has room.
  // Going forwards along an edge costs its cost; going backwards cancels flow and earns the
  // cost back. Fills in each node's cost from the source (meaningful where `reached` is set), the
  // edge it was reached by, and the node at the far end of that edge (-1 where there is none).
  void cheapest_paths(int source, std::vector<bool>& reached, std::vector<int>& dist, std::vector<int>& via,
                      std::vector<int>& came_from) {
    const int n = g.size();
    for (int u = 0; u < n; u++) {
      if (reached[u]) {
        reached[u] = false;
        g.clear_value(u);
      }
    }
    dist.assign(n, 0);
    via.assign(n, -1);
    came_from.assign(n, -1);
    reached[source] = true;
    g.set_value(source, 0);
    for (int round = 0; round < n - 1; round++) {
      bool changed = false;
      for (int k = 0; k < static_cast<int>(capacity.size()); k++) {
        for (bool forwards : {true, false}) {
          int u = forwards ? tail[k] : head[k];
          int v = forwards ? head[k] : tail[k];
          int price = forwards ? cost[k] : -cost[k];
          int room = forwards ? capacity[k] - flow[k] : flow[k];
          if (room > 0 && reached[u] && (!reached[v] || dist[u] + price < dist[v])) {
            g.inspect(tail[k], head[k]);
            reached[v] = true;
            dist[v] = dist[u] + price;
            via[v] = k;
            came_from[v] = u;
            g.set_value(v, dist[v]);
            changed = true;
          }
        }
      }
      if (!changed) {
        break;
      }
    }
  }
};

struct Result {
  int total;              // the value of a maximum flow
  int spent;              // the least total cost of any maximum flow
  std::vector<int> flow;  // the flow on each edge
};

Result min_cost_max_flow(TracedGraph& g, Tracer& t, const std::vector<int>& capacity, int source, int sink) {
  CostNetwork net(g, capacity);
  g.mark_node(sink, "target");
  int total = 0;
  int spent = 0;
  t.set("total flow", 0);
  t.set("total cost", 0);
  std::vector<bool> reached(g.size(), false);
  std::vector<int> dist;
  std::vector<int> via;
  std::vector<int> came_from;

  net.cheapest_paths(source, reached, dist, via, came_from);
  while (reached[sink]) {
    // Walk back from the sink: each step is (edge, the node the flow leaves).
    std::vector<std::pair<int, int>> steps;
    int v = sink;
    while (v != source) {
      steps.emplace_back(via[v], came_from[v]);
      v = came_from[v];
    }
    std::reverse(steps.begin(), steps.end());

    int bottleneck = -1;
    for (const auto& [k, u] : steps) {
      int room = u == net.tail[k] ? net.capacity[k] - net.flow[k] : net.flow[k];
      if (bottleneck == -1 || room < bottleneck) {
        bottleneck = room;
      }
    }
    for (const auto& [k, u] : steps) {
      g.mark_edge(net.tail[k], net.head[k], "path");
    }
    t.set("path cost", dist[sink]);
    t.set("bottleneck", bottleneck);
    for (const auto& [k, u] : steps) {
      if (net.tail[k] != u) {
        t.note("The path runs backwards along " + g.label(net.tail[k]) + " → " + g.label(net.head[k]) + ": " +
               std::to_string(bottleneck) + " of that edge's flow is taken off it, and its cost of " +
               std::to_string(net.cost[k]) + " a unit is refunded");
        net.flow[k] -= bottleneck;
      } else {
        net.flow[k] += bottleneck;
      }
      net.show(k);
    }
    total += bottleneck;
    spent += bottleneck * dist[sink];
    t.set("total flow", total);
    t.set("total cost", spent);
    net.cheapest_paths(source, reached, dist, via, came_from);
  }

  t.note("No path with room is left: the flow is as large as it can be, and no maximum flow costs less");
  return {total, spent, net.flow};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  min_cost_max_flow(g, t, input["capacity"].as_int_vector(), static_cast<int>(input["source"].as_int()),
                    static_cast<int>(input["sink"].as_int()));
}

ALGOVIZ_TOPIC("graphs/min-cost-max-flow", run)

}  // namespace
