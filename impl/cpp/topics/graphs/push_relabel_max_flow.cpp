// Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kHeight = 0;  // the two rows of the table
constexpr int kExcess = 1;

std::vector<std::string> node_names(const TracedGraph& g) {
  std::vector<std::string> names;
  for (int u = 0; u < g.size(); u++) {
    names.push_back(g.label(u));
  }
  return names;
}

// A directed graph whose edge weights are capacities, with a height and an excess at each node.
// The flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
struct Preflow {
  TracedGraph& g;
  Tracer& t;
  std::vector<int> tail;
  std::vector<int> head;
  std::vector<int> capacity;
  std::vector<int> flow;
  std::vector<std::vector<int>> touching;  // the edges into and out of each node
  std::vector<int> height;
  std::vector<int> excess;
  std::vector<int> current;  // where each node resumes in its list of edges
  TracedGrid table;
  TracedQueue active;
  std::vector<bool> queued;
  bool explained = false;  // whether the note about returning flow to the source has been shown

  Preflow(TracedGraph& graph, Tracer& tracer)
      : g(graph),
        t(tracer),
        touching(graph.size()),
        height(graph.size(), 0),
        excess(graph.size(), 0),
        current(graph.size(), 0),
        table(tracer.table("nodes", {"height", "excess"}, node_names(graph))),
        active(tracer.queue("active", "g")),
        queued(graph.size(), false) {
    for (const Edge& edge : g.edges()) {
      tail.push_back(edge.u);
      head.push_back(edge.v);
      capacity.push_back(static_cast<int>(edge.weight));
      flow.push_back(0);
    }
    for (int k = 0; k < static_cast<int>(capacity.size()); k++) {
      g.label_edge(tail[k], head[k], "0/" + std::to_string(capacity[k]));
      touching[tail[k]].push_back(k);
      touching[head[k]].push_back(k);
    }
    for (int u = 0; u < g.size(); u++) {
      table.set(kHeight, u, 0);
      table.set(kExcess, u, 0);
    }
  }

  int other_end(int k, int u) const { return tail[k] == u ? head[k] : tail[k]; }

  // How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
  int room(int k, int u) const { return tail[k] == u ? capacity[k] - flow[k] : flow[k]; }

  // Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow.
  void push(int k, int u, int amount) {
    int v = other_end(k, u);
    flow[k] += tail[k] == u ? amount : -amount;
    g.label_edge(tail[k], head[k], std::to_string(flow[k]) + "/" + std::to_string(capacity[k]));
    if (flow[k] == capacity[k]) {
      g.mark_edge(tail[k], head[k], "rejected");  // full: no room left forwards
    } else if (flow[k] > 0) {
      g.mark_edge(tail[k], head[k], "visited");
    } else {
      g.mark_edge(tail[k], head[k], "idle");
    }
    excess[u] -= amount;
    table.set(kExcess, u, excess[u]);
    excess[v] += amount;
    table.set(kExcess, v, excess[v]);
  }

  void set_height(int u, int h) {
    height[u] = h;
    table.set(kHeight, u, h);
    g.set_value(u, h);
  }

  // Raise u to one above its lowest neighbour that it can still send to.
  void relabel(int u) {
    int lowest = -1;
    for (int k : touching[u]) {
      int v = other_end(k, u);
      if (room(k, u) > 0 && (lowest == -1 || height[v] < lowest)) {
        lowest = height[v];
      }
    }
    set_height(u, lowest + 1);
  }

  void activate(int v) {
    if (!queued[v]) {
      queued[v] = true;
      active.push(v);
      g.mark_node(v, "frontier");
    }
  }

  // Push u's excess downhill, one step at a time, raising u whenever nothing below it has room.
  void discharge(int u, int source, int sink) {
    g.mark_node(u, "active");
    while (excess[u] > 0) {
      if (current[u] == static_cast<int>(touching[u].size())) {
        relabel(u);
        current[u] = 0;
        continue;
      }
      int k = touching[u][current[u]];
      int v = other_end(k, u);
      if (room(k, u) > 0) {
        g.inspect(tail[k], head[k]);
        if (height[u] == height[v] + 1) {
          if (v == source && !explained) {
            explained = true;
            t.note(g.label(u) + " is higher than the source: its surplus goes back where it came from");
          }
          push(k, u, std::min(excess[u], room(k, u)));
          if (v != source && v != sink) {
            activate(v);
          }
          continue;
        }
      }
      current[u]++;
    }
    g.mark_node(u, "idle");
  }
};

struct Result {
  int total;                      // the value of a maximum flow
  std::vector<int> flow;          // the flow on each edge
  std::vector<bool> source_side;  // which nodes are on the source's side of a minimum cut
};

Result max_flow(TracedGraph& g, Tracer& t, int source, int sink) {
  Preflow net(g, t);
  const int n = g.size();
  g.mark_node(sink, "target");
  for (int u = 0; u < n; u++) {
    g.set_value(u, 0);
  }
  net.set_height(source, n);
  for (int k : net.touching[source]) {
    if (net.tail[k] == source) {
      net.push(k, source, net.capacity[k]);  // fill every edge out of the source
      if (net.head[k] != sink) {
        net.activate(net.head[k]);
      }
    }
  }

  while (!net.active.empty()) {
    int u = net.active.pop();
    net.queued[u] = false;
    net.discharge(u, source, sink);
  }

  int total = net.excess[sink];
  t.set("total flow", total);
  // Some height between 0 and n is empty, and flow never goes down more than one step:
  // nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
  int gap = 1;
  while (std::find(net.height.begin(), net.height.end(), gap) != net.height.end()) {
    gap++;
  }
  t.note("No node has excess and none is at height " + std::to_string(gap) +
         ". The nodes above that gap are the source's side of a minimum cut");
  std::vector<bool> source_side(n);
  for (int u = 0; u < n; u++) {
    source_side[u] = net.height[u] > gap;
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

ALGOVIZ_TOPIC("graphs/push-relabel-max-flow", run)

}  // namespace
