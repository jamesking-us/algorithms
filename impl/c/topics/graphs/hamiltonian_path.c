// Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.
#include "algoviz/topic.h"

// The path built so far, kept on a stack, and which nodes it already visits.
typedef struct {
  AvGraph *g;
  bool cycle;  // whether the path must also close up into a cycle
  AvStack *stack;
  AvInts path;
  bool *on_path;
} Search;

// Add u to the path and try to finish it from there. If that fails, take u off again and return false.
static bool extend(Search *s, int u) {
  AvGraph *g = s->g;
  if (s->path.len > 0) {
    av_graph_mark_edge(g, av_last(&s->path), u, "path");
  }
  av_push(&s->path, u);
  s->on_path[u] = true;
  av_stack_push(s->stack, u);
  av_graph_mark_node(g, u, s->path.len == 1 ? "pivot" : "path");

  if (s->path.len == av_graph_size(g)) {
    if (!s->cycle) {
      return true;
    }
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (v == s->path.items[0]) {
        av_graph_mark_edge(g, u, v, "path");  // the edge back to the start closes the cycle
        return true;
      }
    }
  } else {
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (!s->on_path[v] && extend(s, v)) {
        return true;
      }
    }
  }

  // A dead end: no way on from u reaches every node. Step back.
  av_stack_pop(s->stack);
  s->on_path[u] = false;
  s->path.len--;
  av_graph_mark_node(g, u, "idle");
  if (s->path.len > 0) {
    av_graph_mark_edge(g, av_last(&s->path), u, "idle");
  }
  return false;
}

// Return the nodes of a path that visits every node once (closing into a cycle if `cycle`), or nothing if there is none.
static AvInts hamiltonian_path(AvGraph *g, AvTracer *t, bool cycle) {
  Search search = {g, cycle, av_stack(t, "path", "g"), {0}, AV_NEW(bool, av_graph_size(g))};
  // A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
  const int starts = cycle ? 1 : av_graph_size(g);
  for (int start = 0; start < starts; start++) {
    if (extend(&search, start)) {
      for (int i = 0; i < search.path.len; i++) {
        av_graph_mark_node(g, search.path.items[i], "done");
      }
      av_set(t, "length", av_int(search.path.len));
      return search.path;
    }
  }
  av_notef(t, "Every start has been tried: there is no Hamiltonian %s", cycle ? "cycle" : "path");
  return (AvInts){0};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  hamiltonian_path(g, t, av_get_bool(input, "cycle"));
}

ALGOVIZ_TOPIC("graphs/hamiltonian-path", run);
