// Distance-vector routing: every router keeps its best known distance to every destination and the
// neighbour that route goes through. In each round, routers whose distances changed send their whole
// vector to their neighbours, and each router that hears something recomputes every distance as the
// cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
// Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.
#include "algoviz/topic.h"

// A link change: at the start of round `round`, link u-v gets the new cost.
typedef struct {
  int round;
  int u;
  int v;
  int cost;
} Change;

typedef struct {
  int r, c;
} Cell;

// n by n tables of ints, row-major.
typedef struct {
  int n;
  int *dist;
  int *via;
} Tables;

// The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations it
// reaches through v are unreachable, so v never routes back through u.
static int *advertisement(const Tables *tables, int u, int v, int infinity, bool poisoned_reverse) {
  const int n = tables->n;
  int *vector = AV_NEW(int, n);
  memcpy(vector, &tables->dist[u * n], sizeof(int) * (size_t)n);
  if (poisoned_reverse) {
    for (int d = 0; d < n; d++) {
      if (d != u && tables->via[u * n + d] == v) vector[d] = infinity;
    }
  }
  return vector;
}

// Show whether edge u-v carries a route to the watched destination: one way, both ways (a loop), or
// not at all.
static void mark_route(AvGraph *g, const Tables *tables, int watch, int u, int v) {
  const int n = tables->n;
  const bool there = tables->via[u * n + watch] == v;
  const bool back = tables->via[v * n + watch] == u;
  av_graph_mark_edge(g, u, v, there && back ? "path" : there || back ? "tree" : "idle");
}

static int compare_ints(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return (x > y) - (x < y);
}

// Run rounds until no router's vector changes and no link change is left, or max_rounds. A cost of
// `infinity` takes a link down. Return every router's final distances.
static int *distance_vector(AvGraph *g, AvTracer *t, int infinity, int watch, const Change *changes, int nchanges,
                            bool poisoned_reverse, int max_rounds) {
  const int n = av_graph_size(g);
  const char **labels = AV_NEW(const char *, n);
  for (int u = 0; u < n; u++) labels[u] = av_graph_label(g, u);
  AvGrid *table = av_table(t, "distances", labels, n, labels, n);  // row u: router u's distance to each destination
  AvInts *neighbours = AV_NEW(AvInts, n);
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    const AvEdge e = av_graph_edge(g, k);
    av_push(&neighbours[e.u], e.v);
    av_push(&neighbours[e.v], e.u);
  }
  Tables tables = {n, AV_NEW(int, n * n), AV_NEW(int, n * n)};
  int *dist = tables.dist;
  int *via = tables.via;  // next hop of each route
  for (int k = 0; k < n * n; k++) {
    dist[k] = infinity;
    via[k] = -1;
  }
  // heard[u * n + v]: v's last vector to u, NULL if v has said nothing yet.
  int **heard = AV_NEW(int *, n * n);
  for (int u = 0; u < n; u++) {
    dist[u * n + u] = 0;
    via[u * n + u] = u;
    av_grid_set(table, u, u, 0);
  }
  av_graph_mark_node(g, watch, "target");
  av_graph_set_value(g, watch, 0);

  AvInts advertise = {0};  // at first every router sends its vector
  for (int u = 0; u < n; u++) av_push(&advertise, u);
  AV_VEC(Cell) marked = {0};  // cells that changed in the last round
  int rounds = 0;
  int next_change = 0;
  while (rounds < max_rounds) {
    if (advertise.len == 0) {
      if (next_change == nchanges) {
        av_notef(t, "No vector changed in round %d: the tables have converged", rounds);
        return dist;
      }
      av_notef(t, "No vector changed in round %d: the tables have converged, until a link changes", rounds);
      if (rounds < changes[next_change].round - 1) rounds = changes[next_change].round - 1;
    }
    rounds++;
    av_set(t, "round", av_int(rounds));
    bool *hears = AV_NEW(bool, n);  // routers that must recompute

    while (next_change < nchanges && changes[next_change].round <= rounds) {
      const Change change = changes[next_change];
      next_change++;
      const int u = change.u;
      const int v = change.v;
      av_graph_set_weight(g, u, v, change.cost);
      if (change.cost >= infinity) {
        av_graph_label_edge(g, u, v, "down");
        av_notef(t, "The link %s-%s goes down", labels[u], labels[v]);
      } else {
        av_graph_label_edge(g, u, v, NULL);
        av_notef(t, "The link %s-%s now costs %d", labels[u], labels[v], change.cost);
      }
      hears[u] = true;
      hears[v] = true;
      const int ends[] = {u, v};
      for (int k = 0; k < 2; k++) {
        if (!av_ints_contains(&advertise, ends[k])) {
          av_push(&advertise, ends[k]);  // tell the new neighbour, if it is one, what it can reach
        }
      }
      av_sort(advertise.items, advertise.len, sizeof advertise.items[0], compare_ints);
    }

    for (int a = 0; a < advertise.len; a++) {
      const int u = advertise.items[a];
      for (int k = 0; k < neighbours[u].len; k++) {
        const int v = neighbours[u].items[k];
        if (av_graph_weight(g, u, v) < infinity) {
          av_graph_inspect(g, u, v);
          heard[v * n + u] = advertisement(&tables, u, v, infinity, poisoned_reverse);
          hears[v] = true;
        }
      }
    }

    for (int k = 0; k < marked.len; k++) {
      const int r = marked.items[k].r;
      const int c = marked.items[k].c;
      av_grid_mark(table, r, c, dist[r * n + c] >= infinity ? "rejected" : "idle");
    }
    marked.len = 0;
    advertise.len = 0;
    for (int u = 0; u < n; u++) {
      if (!hears[u]) continue;
      bool changed = false;
      for (int d = 0; d < n; d++) {
        if (d == u) continue;
        int best = infinity;
        int hop = -1;
        for (int k = 0; k < neighbours[u].len; k++) {
          const int v = neighbours[u].items[k];
          const int cost = (int)av_graph_weight(g, u, v);
          if (cost >= infinity || heard[u * n + v] == NULL) continue;  // the link is down, or v has said nothing yet
          const int sum = cost + heard[u * n + v][d];
          const int candidate = infinity < sum ? infinity : sum;
          if (candidate < best) {
            best = candidate;
            hop = v;
          }
        }
        if (best == dist[u * n + d] && hop == via[u * n + d]) continue;
        const int old = via[u * n + d];
        dist[u * n + d] = best;
        via[u * n + d] = hop;
        changed = true;
        av_grid_set(table, u, d, best);
        av_grid_mark(table, u, d, "frontier");
        av_push(&marked, (Cell){u, d});
        if (d == watch) {
          av_graph_set_value(g, u, best);
          if (old != hop && old >= 0) mark_route(g, &tables, watch, u, old);
          if (old != hop && hop >= 0) mark_route(g, &tables, watch, u, hop);
        }
      }
      if (changed) av_push(&advertise, u);
    }
  }
  av_notef(t, "Stopped after %d rounds", max_rounds);
  return dist;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Changed");
  av_legend(t, "rejected", "Unreachable");
  av_legend(t, "tree", "Route");
  av_legend(t, "path", "Routing loop");
  av_legend(t, "target", "Destination");
  AvGraph *g = av_graph(t, "network", av_get(input, "graph"), NULL);
  const AvJson *change_list = av_get(input, "changes");
  const int nchanges = av_len(change_list);
  Change *changes = AV_NEW(Change, nchanges);
  for (int k = 0; k < nchanges; k++) {
    const AvJson *change = av_at(change_list, k);
    changes[k] = (Change){(int)av_at_int(change, 0), (int)av_at_int(change, 1), (int)av_at_int(change, 2),
                          (int)av_at_int(change, 3)};
  }
  distance_vector(g, t, (int)av_get_int(input, "infinity"), (int)av_get_int(input, "watch"), changes, nchanges,
                  av_get_bool(input, "poisoned_reverse"), (int)av_get_int(input, "max_rounds"));
}

ALGOVIZ_TOPIC("systems/distance-vector-routing", run);
