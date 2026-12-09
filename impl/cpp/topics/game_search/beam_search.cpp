// Beam search: breadth-first search that keeps only the few most promising states at each level.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Follow the parents back from the goal and mark the path found.
std::vector<int> goal_path(TracedGraph& graph, const std::vector<int>& parent, int start, int goal, int level,
                           Tracer& t) {
  std::vector<int> path = {goal};
  while (path.back() != start) {
    path.push_back(parent[path.back()]);
  }
  std::reverse(path.begin(), path.end());
  for (int k = 0; k < static_cast<int>(path.size()); k++) {
    graph.mark_node(path[k], "path");
    if (k > 0) {
      graph.mark_edge(path[k - 1], path[k], "path");
    }
  }
  t.note("The goal entered the beam at level " + std::to_string(level) + ": a path of " +
         std::to_string(path.size() - 1) + " steps");
  return path;
}

// Search outwards from `start` one level at a time, keeping at each level only the `width` states
// that look closest to the goal by the estimate `guess`. Returns a path to the goal, or nothing if
// the beam runs dry: the states that would have led there were dropped on the way.
std::vector<int> beam_search(TracedGraph& graph, const std::vector<int>& guess, int start, int goal, int width,
                             Tracer& t) {
  TracedQueue beam = t.queue("beam", "map");
  TracedPriorityQueue candidates = t.priority_queue("candidates", "map");
  std::vector<bool> seen(graph.size(), false);
  std::vector<int> parent(graph.size(), -1);
  seen[start] = true;
  beam.push(start);
  graph.mark_node(start, "active");
  int level = 0;
  if (start == goal) {
    return goal_path(graph, parent, start, goal, level, t);
  }
  while (!beam.empty()) {
    level++;
    t.set("level", level);
    // Every state in the beam proposes the states one step on that have not been seen before.
    while (!beam.empty()) {
      const int u = beam.pop();
      graph.mark_node(u, "visited");
      for (const int v : graph.neighbors(u)) {
        if (!seen[v]) {
          seen[v] = true;
          parent[v] = u;
          candidates.push(v, guess[v]);
          graph.mark_node(v, "frontier");
        }
      }
    }
    // Only the best `width` of them go on; the rest are dropped for good.
    int kept = 0;
    while (!candidates.empty()) {
      const int v = candidates.pop();
      if (kept < width) {
        kept++;
        beam.push(v);
        graph.mark_node(v, "active");
        graph.mark_edge(parent[v], v, "tree");
        if (v == goal) {
          return goal_path(graph, parent, start, goal, level, t);
        }
      } else {
        graph.mark_node(v, "rejected");
      }
    }
  }
  t.note("The beam is empty after " + std::to_string(level) +
         " levels: every way to the goal went through a state that was dropped");
  return {};
}

void run(const Json& input, Tracer& t) {
  TracedGraph graph = t.graph("map", input["map"]);
  const std::vector<int> guess = input["guess"].as_int_vector();
  for (int node = 0; node < graph.size(); node++) {
    graph.set_value(node, guess[node]);
  }
  const int goal = static_cast<int>(input["goal"].as_int());
  graph.mark_node(goal, "target");
  beam_search(graph, guess, static_cast<int>(input["start"].as_int()), goal, static_cast<int>(input["width"].as_int()),
              t);
}

ALGOVIZ_TOPIC("game-search/beam-search", run)

}  // namespace
