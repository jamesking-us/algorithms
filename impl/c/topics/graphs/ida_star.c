// IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time.
#include "algoviz/topic.h"

// Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound.
typedef struct {
  AvInts path;          // filled in backwards once the goal is found
  bool has_next_bound;  // whether something went over the bound in this round
  int next_bound;       // the smallest f that went over the bound in this round
  int expanded;
  int route_cost;  // what the route found costs
  AvGraph *g;
  AvTracer *t;
  AvGrid *estimate;  // one row: the estimated cost from each node to the goal
  int goal;
  bool *on_path;
  AvInts touched;  // the nodes shown in this round
} BoundedSearch;

// Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal.
static bool search(BoundedSearch *s, int u, int cost, int bound) {
  AvGraph *g = s->g;
  int h = av_grid_get(s->estimate, 0, u);
  int f = cost + h;
  av_graph_set_value(g, u, f);
  if (!av_ints_contains(&s->touched, u)) {
    av_push(&s->touched, u);
  }
  if (f > bound) {
    av_graph_mark_node(g, u, "rejected");  // over the bound: this round goes no further here
    if (!s->has_next_bound || f < s->next_bound) {
      s->has_next_bound = true;
      s->next_bound = f;
      av_set(s->t, "next bound", av_int(f));
    }
    return false;
  }
  if (u == s->goal) {
    av_push(&s->path, u);
    s->route_cost = cost;
    return true;
  }

  av_graph_mark_node(g, u, "active");
  s->on_path[u] = true;
  ++s->expanded;
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    if (!s->on_path[v]) {
      av_graph_mark_edge(g, u, v, "tree");
      if (search(s, v, cost + (int)av_graph_weight(g, u, v), bound)) {
        av_push(&s->path, u);
        return true;
      }
      av_graph_mark_edge(g, u, v, "idle");
    }
  }
  s->on_path[u] = false;
  av_graph_mark_node(g, u, "visited");
  return false;
}

// Wipe this round's numbers and marks before the next round starts again from the source.
static void clear(BoundedSearch *s) {
  for (int k = 0; k < s->touched.len; k++) {
    int u = s->touched.items[k];
    av_graph_clear_value(s->g, u);
    av_graph_mark_node(s->g, u, u == s->goal ? "target" : "idle");
  }
  s->touched.len = 0;
}

typedef struct {
  AvInts path;
  int rounds;
  int expanded;
} Result;

// Return the nodes of a cheapest path from source to goal (empty if there is none),
// the number of rounds, and the number of node expansions over all rounds.
static Result ida_star(AvGraph *g, AvTracer *t, AvGrid *estimate, int source, int goal) {
  BoundedSearch s = {{0}, false, 0, 0, 0, g, t, estimate, goal, AV_NEW(bool, av_graph_size(g)), {0}};
  av_graph_mark_node(g, goal, "target");
  int bound = av_grid_get(estimate, 0, source);
  int rounds = 0;
  while (true) {
    ++rounds;
    av_set(t, "round", av_int(rounds));
    av_set(t, "bound", av_int(bound));
    s.has_next_bound = false;
    av_set(t, "next bound", av_null());
    bool found = search(&s, source, 0, bound);
    av_set(t, "expanded", av_int(s.expanded));
    if (found) {
      AvInts path = {0};
      for (int k = s.path.len - 1; k >= 0; k--) av_push(&path, s.path.items[k]);
      for (int k = 0; k < path.len; ++k) {
        av_graph_mark_node(g, path.items[k], "path");
        if (k > 0) {
          av_graph_mark_edge(g, path.items[k - 1], path.items[k], "path");
        }
      }
      av_set(t, "route cost", av_int(s.route_cost));
      return (Result){path, rounds, s.expanded};
    }
    if (!s.has_next_bound) {
      av_note(t, "Nothing went over the bound, so every route has been tried: there is no route to the goal");
      return (Result){{0}, rounds, s.expanded};
    }
    clear(&s);
    bound = s.next_bound;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  AvGrid *estimate = av_grid(t, "estimate", av_get(input, "estimate"));
  ida_star(g, t, estimate, (int)av_get_int(input, "source"), (int)av_get_int(input, "goal"));
}

ALGOVIZ_TOPIC("graphs/ida-star", run);
