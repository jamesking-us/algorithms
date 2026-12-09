// Bidirectional search: breadth-first search from both ends at once, until the two meet.
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One of the two searches: its queue, what it has reached, and how it got there.
struct Side {
  TracedQueue queue;
  std::vector<int> parent;
  std::vector<int> dist;  // -1: not reached by this search
  std::string finished;   // the state its processed nodes are shown in
  int processed = 0;      // how many nodes it has taken out of its queue

  Side(TracedGraph& g, Tracer& t, const std::string& name, int start, std::string finished_state)
      : queue(t.queue(name, "g")), parent(g.size(), -1), dist(g.size(), -1), finished(std::move(finished_state)) {
    dist[start] = 0;
    g.set_value(start, 0);
    g.mark_node(start, "frontier");
    queue.push(start);
  }
};

// Process every node now in the queue: one whole layer.
// Returns the edge (u, v) on which this search first touches a node of the other one.
std::optional<std::pair<int, int>> expand_layer(TracedGraph& g, Side& side, const Side& other) {
  for (int count = side.queue.size(); count > 0; count--) {
    int u = side.queue.pop();
    side.processed++;
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      if (other.dist[v] != -1) {
        return std::make_pair(u, v);  // v belongs to the other search: the two have met
      }
      if (side.dist[v] == -1) {
        side.dist[v] = side.dist[u] + 1;
        side.parent[v] = u;
        g.set_value(v, side.dist[v]);
        g.mark_edge(u, v, "tree");
        g.mark_node(v, "frontier");
        side.queue.push(v);
      }
    }
    g.mark_node(u, side.finished);
  }
  return std::nullopt;
}

// The nodes from `node` back to where this search started.
std::vector<int> walk_back(const Side& side, int node) {
  std::vector<int> nodes{node};
  while (side.parent[nodes.back()] != -1) {
    nodes.push_back(side.parent[nodes.back()]);
  }
  return nodes;
}

// Return the nodes of a shortest path from source to target, or an empty list if there is none.
std::vector<int> bidirectional_search(TracedGraph& g, Tracer& t, int source, int target) {
  if (source == target) {
    g.mark_node(source, "path");
    return {source};
  }
  Side forward(g, t, "forward", source, "visited");
  Side backward(g, t, "backward", target, "done");

  std::optional<std::pair<int, int>> meeting;
  Side* turn = &forward;
  Side* waiting = &backward;
  while (!meeting && !turn->queue.empty() && !waiting->queue.empty()) {
    meeting = expand_layer(g, *turn, *waiting);
    t.set("nodes processed", forward.processed + backward.processed);
    std::swap(turn, waiting);
  }
  if (!meeting) {
    t.note("One search has nothing left to explore, so no path joins the two ends");
    return {};
  }

  // The meeting edge has one end in each search: a was reached from the source, b from the target.
  bool forward_found = forward.dist[meeting->first] != -1;
  int a = forward_found ? meeting->first : meeting->second;
  int b = forward_found ? meeting->second : meeting->first;
  std::vector<int> path = walk_back(forward, a);
  std::reverse(path.begin(), path.end());
  for (int node : walk_back(backward, b)) {
    path.push_back(node);
  }
  t.note("The searches meet on edge " + g.label(a) + " – " + g.label(b) + ": " + std::to_string(forward.dist[a]) +
         " + 1 + " + std::to_string(backward.dist[b]) + " = " + std::to_string(path.size() - 1) + " edges");
  for (std::size_t k = 0; k < path.size(); k++) {
    g.mark_node(path[k], "path");
    if (k + 1 < path.size()) {
      g.mark_edge(path[k], path[k + 1], "path");
    }
  }
  return path;
}

// How many nodes ordinary breadth-first search from the source takes out of its queue
// before it reaches the target, or before it gives up. Runs untraced, for comparison.
int nodes_processed_by_plain_search(const TracedGraph& g, int source, int target) {
  std::vector<std::vector<int>> adjacent(g.size());
  for (const Edge& edge : g.edges()) {
    adjacent[edge.u].push_back(edge.v);
    adjacent[edge.v].push_back(edge.u);
  }
  std::vector<bool> seen(g.size(), false);
  seen[source] = true;
  std::vector<int> queue{source};
  std::size_t processed = 0;
  while (processed < queue.size() && !seen[target]) {
    int u = queue[processed];
    processed++;
    for (int v : adjacent[u]) {
      if (!seen[v]) {
        seen[v] = true;
        queue.push_back(v);
      }
    }
  }
  return static_cast<int>(processed);
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  int source = static_cast<int>(input["source"].as_int());
  int target = static_cast<int>(input["target"].as_int());
  bidirectional_search(g, t, source, target);
  int plain = nodes_processed_by_plain_search(g, source, target);
  t.note("Breadth-first search from " + g.label(source) + " alone would have processed " + std::to_string(plain) +
         " nodes to learn the same");
}

ALGOVIZ_TOPIC("graphs/bidirectional-search", run)

}  // namespace
