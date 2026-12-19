// Beam search: breadth-first search that keeps only the few most promising states at each level.
#include "algoviz/topic.h"

// Follow the parents back from the goal and mark the path found.
static AvInts goal_path(AvGraph *graph, const int *parent, int start, int goal, int level, AvTracer *t) {
  AvInts path = {0};
  av_push(&path, goal);
  while (av_last(&path) != start) {
    const int previous = parent[av_last(&path)];
    av_push(&path, previous);
  }
  for (int i = 0, j = path.len - 1; i < j; i++, j--) {
    const int swap = path.items[i];
    path.items[i] = path.items[j];
    path.items[j] = swap;
  }
  for (int k = 0; k < path.len; k++) {
    av_graph_mark_node(graph, path.items[k], "path");
    if (k > 0) {
      av_graph_mark_edge(graph, path.items[k - 1], path.items[k], "path");
    }
  }
  av_note(t, av_format("The goal entered the beam at level %d: a path of %d steps", level, path.len - 1));
  return path;
}

// Search outwards from `start` one level at a time, keeping at each level only the `width` states
// that look closest to the goal by the estimate `guess`. Returns a path to the goal, or nothing if
// the beam runs dry: the states that would have led there were dropped on the way.
static AvInts beam_search(AvGraph *graph, const int *guess, int start, int goal, int width, AvTracer *t) {
  AvQueue *beam = av_queue(t, "beam", "map");
  AvPriorityQueue *candidates = av_priority_queue(t, "candidates", "map");
  bool *seen = AV_NEW(bool, av_graph_size(graph));
  int *parent = AV_NEW(int, av_graph_size(graph));
  for (int node = 0; node < av_graph_size(graph); node++) {
    parent[node] = -1;
  }
  seen[start] = true;
  av_queue_push(beam, start);
  av_graph_mark_node(graph, start, "active");
  int level = 0;
  if (start == goal) {
    return goal_path(graph, parent, start, goal, level, t);
  }
  while (!av_queue_empty(beam)) {
    level++;
    av_set(t, "level", av_int(level));
    // Every state in the beam proposes the states one step on that have not been seen before.
    while (!av_queue_empty(beam)) {
      const int u = av_queue_pop(beam);
      av_graph_mark_node(graph, u, "visited");
      for (int k = 0; k < av_graph_degree(graph, u); k++) {
        const int v = av_graph_neighbor(graph, u, k);
        if (!seen[v]) {
          seen[v] = true;
          parent[v] = u;
          av_priority_queue_push(candidates, v, guess[v]);
          av_graph_mark_node(graph, v, "frontier");
        }
      }
    }
    // Only the best `width` of them go on; the rest are dropped for good.
    int kept = 0;
    while (!av_priority_queue_empty(candidates)) {
      const int v = av_priority_queue_pop(candidates);
      if (kept < width) {
        kept++;
        av_queue_push(beam, v);
        av_graph_mark_node(graph, v, "active");
        av_graph_mark_edge(graph, parent[v], v, "tree");
        if (v == goal) {
          return goal_path(graph, parent, start, goal, level, t);
        }
      } else {
        av_graph_mark_node(graph, v, "rejected");
      }
    }
  }
  av_note(t, av_format("The beam is empty after %d levels: every way to the goal went through a state that was dropped",
                       level));
  return (AvInts){0};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *graph = av_graph(t, "map", av_get(input, "map"), NULL);
  const int *guess = av_as_ints(av_get(input, "guess"));
  for (int node = 0; node < av_graph_size(graph); node++) {
    av_graph_set_value(graph, node, guess[node]);
  }
  const int goal = (int)av_get_int(input, "goal");
  av_graph_mark_node(graph, goal, "target");
  beam_search(graph, guess, (int)av_get_int(input, "start"), goal, (int)av_get_int(input, "width"), t);
}

ALGOVIZ_TOPIC("game-search/beam-search", run);
