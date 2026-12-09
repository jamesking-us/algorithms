// Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.
#include <algorithm>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double INFINITE = std::numeric_limits<double>::infinity();

// Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or an empty list if
// there is none. The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
std::vector<int> cheapest_path(const TracedGraph& g, int source, int target, const std::vector<bool>& removed_node,
                               const std::vector<std::vector<bool>>& removed_edge) {
  const int n = g.size();
  std::vector<double> dist(n, INFINITE);
  std::vector<int> parent(n, -1);
  std::vector<bool> done(n, false);
  dist[source] = 0;
  while (true) {
    int u = -1;
    for (int v = 0; v < n; ++v) {
      if (!done[v] && !removed_node[v] && dist[v] < INFINITE && (u == -1 || dist[v] < dist[u])) {
        u = v;
      }
    }
    if (u == -1 || u == target) {
      break;
    }
    done[u] = true;
    for (int v : g.neighbors(u)) {
      if (removed_node[v] || removed_edge[u][v]) {
        continue;
      }
      double candidate = dist[u] + g.weight(u, v);
      if (candidate < dist[v]) {
        dist[v] = candidate;
        parent[v] = u;
      }
    }
  }
  if (dist[target] == INFINITE) {
    return {};
  }
  std::vector<int> path{target};
  while (path.back() != source) {
    path.push_back(parent[path.back()]);
  }
  std::reverse(path.begin(), path.end());
  return path;
}

int path_cost(const TracedGraph& g, const std::vector<int>& path) {
  double total = 0;
  for (std::size_t i = 0; i + 1 < path.size(); ++i) {
    total += g.weight(path[i], path[i + 1]);
  }
  return static_cast<int>(total);
}

// The path as its node labels, e.g. "C-E-F-H (cost 5)".
std::string describe(const TracedGraph& g, const std::vector<int>& path) {
  std::string text;
  for (std::size_t i = 0; i < path.size(); ++i) {
    if (i > 0) {
      text += "-";
    }
    text += g.label(path[i]);
  }
  return text + " (cost " + std::to_string(path_cost(g, path)) + ")";
}

struct Yen {
  TracedGraph& g;
  Tracer& t;
  std::vector<std::vector<int>> found;       // the paths found so far, cheapest first
  std::vector<std::vector<int>> candidates;  // every candidate ever offered, in order: its number is its place here
  TracedPriorityQueue queue;
  std::vector<std::vector<bool>> in_found;  // edges on a path found so far

  Yen(TracedGraph& graph, Tracer& tracer)
      : g(graph),
        t(tracer),
        queue(tracer.priority_queue("candidates")),
        in_found(graph.size(), std::vector<bool>(graph.size(), false)) {}

  void accept(const std::vector<int>& path) {
    found.push_back(path);
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
      in_found[path[i]][path[i + 1]] = true;
      if (!g.directed()) {
        in_found[path[i + 1]][path[i]] = true;
      }
      g.mark_edge(path[i], path[i + 1], "path");
    }
    t.set("path " + std::to_string(found.size()), describe(g, path));
  }

  // Put an edge back as it was: part of a path found, or plain.
  void restore(int u, int v) { g.mark_edge(u, v, in_found[u][v] ? "path" : "idle"); }

  // Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already.
  void spur(const std::vector<int>& previous, int i, int target) {
    const int n = g.size();
    std::vector<int> root(previous.begin(), previous.begin() + i + 1);
    int spur_node = previous[i];
    std::vector<bool> removed_node(n, false);
    std::vector<std::vector<bool>> removed_edge(n, std::vector<bool>(n, false));
    // The root path may not be crossed again, and no found path that shares the root may be followed onwards.
    for (int k = 0; k < i; ++k) {
      removed_node[root[k]] = true;
    }
    for (const auto& path : found) {
      if (static_cast<int>(path.size()) > i + 1 && std::equal(root.begin(), root.end(), path.begin())) {
        removed_edge[path[i]][path[i + 1]] = true;
      }
    }

    g.mark_node(spur_node, "pivot");
    for (int k = 0; k < i; ++k) {
      g.mark_node(root[k], "rejected");
      g.mark_edge(root[k], root[k + 1], "tree");
    }
    std::vector<std::pair<int, int>> removed;
    for (int u = 0; u < n; ++u) {
      for (int v = 0; v < n; ++v) {
        if (removed_edge[u][v]) {
          removed.emplace_back(u, v);
        }
      }
    }
    for (const auto& [u, v] : removed) {
      g.mark_edge(u, v, "rejected");
    }

    std::vector<int> detour = cheapest_path(g, spur_node, target, removed_node, removed_edge);
    if (!detour.empty()) {
      for (std::size_t k = 0; k + 1 < detour.size(); ++k) {
        g.mark_edge(detour[k], detour[k + 1], "frontier");
      }
      std::vector<int> whole(root.begin(), root.end() - 1);
      whole.insert(whole.end(), detour.begin(), detour.end());
      if (std::find(candidates.begin(), candidates.end(), whole) != candidates.end()) {
        t.note("Spur from " + g.label(spur_node) + " gives " + describe(g, whole) + " again: it is already a candidate");
      } else {
        candidates.push_back(whole);
        queue.push(static_cast<int>(candidates.size()), path_cost(g, whole));
        t.note("Spur from " + g.label(spur_node) + ": candidate " + std::to_string(candidates.size()) + " is " +
               describe(g, whole));
      }
      for (std::size_t k = 0; k + 1 < detour.size(); ++k) {
        restore(detour[k], detour[k + 1]);
      }
    } else {
      t.note("Spur from " + g.label(spur_node) + ": with those edges removed the target cannot be reached");
    }

    for (const auto& [u, v] : removed) {
      restore(u, v);
    }
    for (int k = 0; k < i; ++k) {
      g.mark_node(root[k], "idle");
      restore(root[k], root[k + 1]);
    }
    g.mark_node(spur_node, "idle");
  }
};

// Return up to k loopless paths from source to target, cheapest first.
std::vector<std::vector<int>> yen(TracedGraph& g, Tracer& t, int source, int target, int k) {
  Yen search(g, t);
  g.mark_node(target, "target");
  std::vector<bool> nothing_removed(g.size(), false);
  std::vector<std::vector<bool>> no_edge_removed(g.size(), std::vector<bool>(g.size(), false));
  std::vector<int> first = cheapest_path(g, source, target, nothing_removed, no_edge_removed);
  if (first.empty()) {
    t.note("The target cannot be reached at all");
    return {};
  }
  search.accept(first);
  while (static_cast<int>(search.found.size()) < k) {
    std::vector<int> previous = search.found.back();
    for (int i = 0; i + 1 < static_cast<int>(previous.size()); ++i) {
      search.spur(previous, i, target);
    }
    if (search.queue.empty()) {
      t.note("No candidates are left: there are only " + std::to_string(search.found.size()) + " loopless paths");
      break;
    }
    int best = search.queue.pop();
    search.accept(search.candidates[best - 1]);
  }
  return search.found;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Spur node");
  t.legend("tree", "Root path");
  t.legend("rejected", "Removed");
  t.legend("frontier", "Detour");
  t.legend("path", "Path found");
  TracedGraph g = t.graph("g", input["graph"]);
  yen(g, t, static_cast<int>(input["source"].as_int()), static_cast<int>(input["target"].as_int()),
      static_cast<int>(input["k"].as_int()));
}

ALGOVIZ_TOPIC("graphs/yen-k-shortest-paths", run)

}  // namespace
