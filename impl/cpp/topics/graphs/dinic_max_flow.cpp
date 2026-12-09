// Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once.
#include <algorithm>
#include <string>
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
  Tracer& t;
  TracedGrid table;
  std::vector<int> tail;
  std::vector<int> head;
  std::vector<int> capacity;
  std::vector<int> flow;
  std::vector<std::vector<int>> touching;  // the edges into and out of each node
  std::vector<int> level;                  // how many edges from the source, or -1 if out of reach
  std::vector<std::size_t> next_edge;      // where each node resumes in its list of edges
  std::vector<bool> dead_end;
  bool explained = false;  // whether the note about dead ends has been shown

  FlowNetwork(TracedGraph& graph, Tracer& tracer)
      : g(graph),
        t(tracer),
        table(tracer.table("edges", {"flow", "limit"}, edge_names(graph))),
        touching(graph.size()),
        level(graph.size(), -1),
        next_edge(graph.size(), 0),
        dead_end(graph.size(), false) {
    for (const Edge& edge : g.edges()) {
      tail.push_back(edge.u);
      head.push_back(edge.v);
      capacity.push_back(static_cast<int>(edge.weight));
      flow.push_back(0);
    }
    for (int k = 0; k < static_cast<int>(capacity.size()); k++) {
      table.set(kCapacity, k, capacity[k]);
      table.set(kFlow, k, 0);
      touching[tail[k]].push_back(k);
      touching[head[k]].push_back(k);
    }
  }

  int other_end(int k, int u) const { return tail[k] == u ? head[k] : tail[k]; }

  // How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
  int room(int k, int u) const { return tail[k] == u ? capacity[k] - flow[k] : flow[k]; }

  // Colour edge k by how full it is.
  void show(int k) {
    if (flow[k] == capacity[k]) {
      g.mark_edge(tail[k], head[k], "rejected");  // full: no room left forwards
    } else if (flow[k] > 0) {
      g.mark_edge(tail[k], head[k], "visited");
    } else {
      g.mark_edge(tail[k], head[k], "idle");
    }
  }

  // Breadth-first search using only edges with room: give every node it reaches its level.
  // Returns whether the sink was reached, and stops there: nothing as far away as the sink
  // can be on a shortest path to it. Each node's pointer goes back to its first edge.
  bool find_levels(int source, int sink) {
    const int n = g.size();
    for (int u = 0; u < n; u++) {
      if (dead_end[u]) {
        dead_end[u] = false;
        g.mark_node(u, "idle");
      }
    }
    std::vector<bool> shown(n);
    for (int u = 0; u < n; u++) {
      shown[u] = level[u] != -1;
    }
    level.assign(n, -1);
    next_edge.assign(n, 0);
    level[source] = 0;
    g.set_value(source, 0);
    std::vector<int> queue{source};
    for (std::size_t next = 0; next < queue.size() && level[sink] == -1; next++) {
      int u = queue[next];
      for (int k : touching[u]) {
        int v = other_end(k, u);
        if (room(k, u) > 0 && level[v] == -1 && level[sink] == -1) {
          g.inspect(tail[k], head[k]);
          level[v] = level[u] + 1;
          g.set_value(v, level[v]);
          queue.push_back(v);
        }
      }
    }
    for (int u = 0; u < n; u++) {
      if (shown[u] && level[u] == -1) {
        g.clear_value(u);  // reached in the last phase, out of reach now
      }
    }
    return level[sink] != -1;
  }

  // Depth-first search: send up to `limit` from u to the sink along one path that gains a level
  // at every step. Returns how much was sent. An edge that turns out to be useless is never
  // looked at again in this phase, because the node's pointer has moved past it.
  int send(int u, int sink, int limit) {
    if (u == sink) {
      t.set("bottleneck", limit);
      return limit;
    }
    t.enter("send", {{"node", g.label(u)}, {"limit", limit}});
    while (next_edge[u] < touching[u].size()) {
      int k = touching[u][next_edge[u]];
      int v = other_end(k, u);
      if (room(k, u) > 0 && level[v] == level[u] + 1 && !dead_end[v]) {
        g.mark_edge(tail[k], head[k], "path");
        int sent = send(v, sink, std::min(limit, room(k, u)));
        if (sent > 0) {
          push(k, u, sent);
          t.exit();
          return sent;  // the pointer stays: this edge may have room for the next path too
        }
        show(k);
        if (!explained) {
          explained = true;
          t.note("Nothing more can leave " + g.label(v) + " in this phase. " + g.label(u) +
                 "'s pointer moves on, so the phase never tries " + g.label(tail[k]) + " → " + g.label(head[k]) +
                 " again");
        }
      }
      next_edge[u]++;
    }
    if (level[u] > 0) {
      dead_end[u] = true;  // nothing more can leave u in this phase
      g.mark_node(u, "rejected");
    }
    t.exit();
    return 0;
  }

  // Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.
  void push(int k, int u, int amount) {
    if (tail[k] != u) {
      t.note("The path runs backwards along " + g.label(tail[k]) + " → " + g.label(head[k]) + ": " +
             std::to_string(amount) + " of that edge's flow is sent another way");
    }
    flow[k] += tail[k] == u ? amount : -amount;
    table.set(kFlow, k, flow[k]);
    show(k);
  }
};

struct Result {
  int total;                      // the value of a maximum flow
  std::vector<int> flow;          // the flow on each edge
  std::vector<bool> source_side;  // which nodes are on the source's side of a minimum cut
  int phases;                     // how many phases it took
};

Result max_flow(TracedGraph& g, Tracer& t, int source, int sink) {
  FlowNetwork net(g, t);
  g.mark_node(sink, "target");
  int total = 0;
  t.set("total flow", 0);
  int everything = 0;  // no flow can exceed what leaves the source
  for (std::size_t k = 0; k < net.capacity.size(); k++) {
    if (net.tail[k] == source) {
      everything += net.capacity[k];
    }
  }

  int phases = 0;
  while (net.find_levels(source, sink)) {
    phases++;
    t.set("phase", phases);
    // A blocking flow: keep sending along level-gaining paths until none is left.
    int sent = net.send(source, sink, everything);
    while (sent > 0) {
      total += sent;
      t.set("total flow", total);
      sent = net.send(source, sink, everything);
    }
  }

  t.note("The sink has no level: no path with room is left. The nodes with a level are the source's side of a "
         "minimum cut");
  std::vector<bool> source_side(g.size());
  for (int u = 0; u < g.size(); u++) {
    source_side[u] = net.level[u] != -1;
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
  return {total, net.flow, source_side, phases};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  max_flow(g, t, static_cast<int>(input["source"].as_int()), static_cast<int>(input["sink"].as_int()));
}

ALGOVIZ_TOPIC("graphs/dinic-max-flow", run)

}  // namespace
