// Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
// force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
// H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).
#include "algoviz/topic.h"

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

static const char *names(const AvStrs *labels) {
  const char *text = "";
  for (int i = 0; i < labels->len; i++) text = av_format("%s%s%s", text, i > 0 ? ", " : "", labels->items[i]);
  return text;
}

static int popcount(int mask) {
  int count = 0;
  for (; mask != 0; mask >>= 1) count += mask & 1;
  return count;
}

// -- Vertex cover ----------------------------------------------------------------------------------

// Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover.
static AvInts matching_cover(AvGraph *g, AvTracer *t) {
  bool *covered = AV_NEW(bool, av_graph_size(g));
  AvInts cover = {0};
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    av_graph_inspect(g, e.u, e.v);
    if (!covered[e.u] && !covered[e.v]) {
      covered[e.u] = true;
      covered[e.v] = true;
      av_push(&cover, e.u);
      av_push(&cover, e.v);
      av_graph_mark_edge(g, e.u, e.v, "path");  // no other taken edge shares an end with this one
      av_graph_mark_node(g, e.u, "done");
      av_graph_mark_node(g, e.v, "done");
      av_set(t, "cover", av_int(cover.len));
    } else {
      av_graph_mark_edge(g, e.u, e.v, "visited");  // already covered by an end taken earlier
    }
  }
  return cover;
}

// The smallest set of nodes touching every edge, by trying every set in order of size.
static AvInts smallest_cover(const AvGraph *g) {
  const int n = av_graph_size(g);
  AvInts best = {0};
  for (int u = 0; u < n; u++) av_push(&best, u);
  for (int mask = 0; mask < (1 << n); mask++) {
    if (popcount(mask) >= best.len) continue;
    bool covers = true;
    for (int k = 0; k < av_graph_edge_count(g); k++) {
      AvEdge e = av_graph_edge(g, k);
      if (((mask >> e.u) & 1) == 0 && ((mask >> e.v) & 1) == 0) covers = false;
    }
    if (covers) {
      best.len = 0;
      for (int u = 0; u < n; u++) {
        if ((mask >> u) & 1) av_push(&best, u);
      }
    }
  }
  return best;
}

static void vertex_cover(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Taken edge");
  av_legend(t, "done", "In the cover");
  av_legend(t, "visited", "Already covered");
  av_legend(t, "target", "In a smallest cover");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  av_note(t, "Take any edge with neither end covered, and put both its ends in the cover");
  const AvInts cover = matching_cover(g, t);
  const int size = cover.len;
  const int taken = size / 2;
  av_notef(t,
           "The %d taken edges share no ends, so any cover needs a different node for each of them: at least %d nodes. "
           "This cover has %d, so it is at most twice the smallest",
           taken, taken, size);
  const AvInts best = smallest_cover(g);
  AvStrs labels = {0};
  for (int i = 0; i < best.len; i++) {
    av_graph_mark_node(g, best.items[i], "target");
    av_push(&labels, av_graph_label(g, best.items[i]));
  }
  const int smallest = best.len;
  av_set(t, "smallest cover", av_int(smallest));
  av_notef(t, "Trying every set of nodes finds a smallest cover: %s, %d nodes. The ratio is %s", names(&labels), smallest,
           decimal((double)size / smallest));
}

// -- Set cover -------------------------------------------------------------------------------------

// Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken.
static AvInts greedy_set_cover(AvGrid *table, const AvInts *members, int count, int elements, AvTracer *t) {
  const int new_col = elements;  // the column that counts each set's uncovered elements
  bool *covered = AV_NEW(bool, elements);
  bool *taken = AV_NEW(bool, count);
  AvInts chosen = {0};
  int remaining = elements;
  while (remaining > 0) {
    int best = -1;
    int best_gain = 0;
    for (int s = 0; s < count; s++) {
      if (taken[s]) continue;
      int gain = 0;
      for (int i = 0; i < members[s].len; i++) {
        if (!covered[members[s].items[i]]) gain++;
      }
      av_grid_set(table, s, new_col, gain);
      if (gain > best_gain) {
        best = s;
        best_gain = gain;
      }
    }
    taken[best] = true;
    av_push(&chosen, best);
    av_grid_mark(table, best, new_col, "target");
    for (int i = 0; i < members[best].len; i++) {
      int e = members[best].items[i];
      av_grid_mark(table, best, e, "path");
      if (!covered[e]) {
        covered[e] = true;
        remaining--;
        for (int s = 0; s < count; s++) {
          if (s != best && av_ints_contains(&members[s], e)) {
            av_grid_mark(table, s, e, "rejected");  // covered now: it no longer counts for this set
          }
        }
      }
    }
    av_set(t, "sets taken", av_int(chosen.len));
    av_set(t, "uncovered", av_int(remaining));
  }
  return chosen;
}

// The fewest sets whose union is everything, by trying every choice of sets.
static AvInts smallest_set_cover(const AvInts *members, int count, int elements) {
  AvInts best = {0};
  for (int s = 0; s < count; s++) av_push(&best, s);
  bool *covered = AV_NEW(bool, elements);
  for (int mask = 0; mask < (1 << count); mask++) {
    if (popcount(mask) >= best.len) continue;
    for (int e = 0; e < elements; e++) covered[e] = false;
    int reached = 0;
    for (int s = 0; s < count; s++) {
      if (((mask >> s) & 1) == 0) continue;
      for (int i = 0; i < members[s].len; i++) {
        int e = members[s].items[i];
        if (!covered[e]) {
          covered[e] = true;
          reached++;
        }
      }
    }
    if (reached == elements) {
      best.len = 0;
      for (int s = 0; s < count; s++) {
        if ((mask >> s) & 1) av_push(&best, s);
      }
    }
  }
  return best;
}

static void set_cover(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Taken");
  av_legend(t, "path", "Covered by a taken set");
  av_legend(t, "rejected", "Already covered");
  const int elements = (int)av_get_int(input, "elements");
  const AvJson *sets = av_get(input, "sets");
  const int count = av_len(sets);
  const char **labels = AV_NEW(const char *, count);
  AvInts *members = AV_NEW(AvInts, count);
  for (int s = 0; s < count; s++) {
    const AvJson *set = av_at(sets, s);
    labels[s] = av_get_str(set, "name");
    const AvJson *items = av_get(set, "items");
    for (int i = 0; i < av_len(items); i++) av_push(&members[s], (int)av_at_int(items, i) - 1);
  }
  const char **columns = AV_NEW(const char *, elements + 1);
  for (int e = 0; e < elements; e++) columns[e] = av_format("%d", e + 1);
  columns[elements] = "new";
  AvGrid *table = av_table(t, "sets", labels, count, columns, elements + 1);
  for (int s = 0; s < count; s++) {
    for (int i = 0; i < members[s].len; i++) av_grid_set(table, s, members[s].items[i], 1);
  }
  av_note(t, "Each round, count the uncovered elements in every set and take the set with the most");
  const AvInts chosen = greedy_set_cover(table, members, count, elements, t);
  const AvInts best = smallest_set_cover(members, count, elements);
  int largest = 0;
  for (int s = 0; s < count; s++) {
    if (members[s].len > largest) largest = members[s].len;
  }
  double bound = 0.0;
  for (int k = 1; k <= largest; k++) bound += 1.0 / k;
  av_set(t, "smallest cover", av_int(best.len));
  AvStrs chosen_names = {0};
  for (int i = 0; i < chosen.len; i++) av_push(&chosen_names, labels[chosen.items[i]]);
  AvStrs best_names = {0};
  for (int i = 0; i < best.len; i++) av_push(&best_names, labels[best.items[i]]);
  av_notef(t,
           "Greedy took %d sets: %s. Trying every choice finds %d: %s. The guarantee is a factor of at most 1 + 1/2 + "
           "... + 1/%d = %s",
           chosen.len, names(&chosen_names), best.len, names(&best_names), largest, decimal(bound));
}

// -- Christofides ----------------------------------------------------------------------------------

typedef struct {
  int first;
  int second;
} Pair;

typedef AV_VEC(Pair) Pairs;

// City-block distance: a metric, so every detour is at least as long as the direct route.
static int distance(const Pair *points, int a, int b) {
  return abs(points[a].first - points[b].first) + abs(points[a].second - points[b].second);
}

// Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join.
static Pairs spanning_tree(const Pair *points, int n) {
  bool *joined = AV_NEW(bool, n);
  int *key = AV_NEW(int, n);  // the shortest link from the tree to each point, or -1
  int *parent = AV_NEW(int, n);
  for (int v = 0; v < n; v++) {
    key[v] = -1;
    parent[v] = -1;
  }
  key[0] = 0;
  Pairs order = {0};
  for (int step = 0; step < n; step++) {
    int u = -1;
    for (int v = 0; v < n; v++) {
      if (!joined[v] && key[v] >= 0 && (u == -1 || key[v] < key[u])) u = v;
    }
    joined[u] = true;
    if (parent[u] >= 0) av_push(&order, (Pair){parent[u], u});
    for (int v = 0; v < n; v++) {
      const int d = distance(points, u, v);
      if (!joined[v] && (key[v] < 0 || d < key[v])) {
        key[v] = d;
        parent[v] = u;
      }
    }
  }
  return order;
}

// The pairing of the odd points with the least total distance, by trying every pairing.
static Pairs best_matching(const Pair *points, const AvInts *odd) {
  if (odd->len == 0) return (Pairs){0};
  const int first = odd->items[0];
  Pairs best = {0};
  int best_length = -1;
  for (int k = 1; k < odd->len; k++) {
    AvInts others = {0};
    for (int i = 1; i < odd->len; i++) {
      if (i != k) av_push(&others, odd->items[i]);
    }
    const Pairs rest = best_matching(points, &others);
    int length = distance(points, first, odd->items[k]);
    for (int i = 0; i < rest.len; i++) length += distance(points, rest.items[i].first, rest.items[i].second);
    if (best_length == -1 || length < best_length) {
      best_length = length;
      best = (Pairs){0};
      av_push(&best, (Pair){first, odd->items[k]});
      for (int i = 0; i < rest.len; i++) av_push(&best, rest.items[i]);
    }
  }
  return best;
}

// Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once.
static AvInts euler_circuit(int n, const Pairs *links) {
  AvInts *around = AV_NEW(AvInts, n);  // the links at each point, by number
  for (int k = 0; k < links->len; k++) {
    av_push(&around[links->items[k].first], k);
    av_push(&around[links->items[k].second], k);
  }
  bool *used = AV_NEW(bool, links->len);
  int *next_link = AV_NEW(int, n);
  AvInts stack = {0};
  av_push(&stack, 0);
  AvInts circuit = {0};
  while (stack.len > 0) {
    const int u = av_last(&stack);
    while (next_link[u] < around[u].len && used[around[u].items[next_link[u]]]) next_link[u]++;
    if (next_link[u] == around[u].len) {
      av_push(&circuit, u);
      stack.len--;
    } else {
      const int k = around[u].items[next_link[u]];
      used[k] = true;
      av_push(&stack, links->items[k].first == u ? links->items[k].second : links->items[k].first);
    }
  }
  for (int i = 0, j = circuit.len - 1; i < j; i++, j--) {
    int swap = circuit.items[i];
    circuit.items[i] = circuit.items[j];
    circuit.items[j] = swap;
  }
  return circuit;
}

static int tour_length(const Pair *points, const int *tour, int count) {
  int length = 0;
  for (int i = 0; i < count; i++) length += distance(points, tour[i], tour[(i + 1) % count]);
  return length;
}

static void permute(const Pair *points, int *order, int count, int k, int *best) {
  if (k == count) {
    int *tour = AV_NEW(int, count + 1);
    tour[0] = 0;
    for (int i = 0; i < count; i++) tour[i + 1] = order[i];
    const int length = tour_length(points, tour, count + 1);
    if (*best == -1 || length < *best) *best = length;
    return;
  }
  for (int i = k; i < count; i++) {
    int swap = order[k];
    order[k] = order[i];
    order[i] = swap;
    permute(points, order, count, k + 1, best);
    swap = order[k];
    order[k] = order[i];
    order[i] = swap;
  }
}

// The length of the shortest tour, by trying every order of the points after the first.
static int shortest_tour(const Pair *points, int n) {
  int *order = AV_NEW(int, n);
  for (int p = 1; p < n; p++) order[p - 1] = p;
  int best = -1;
  permute(points, order, n - 1, 0, &best);
  return best;
}

static bool contains(const Pairs *pairs, int a, int b) {
  for (int i = 0; i < pairs->len; i++) {
    int x = pairs->items[i].first;
    int y = pairs->items[i].second;
    if ((x == a && y == b) || (x == b && y == a)) return true;
  }
  return false;
}

static void christofides(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "Spanning tree");
  av_legend(t, "frontier", "Odd degree");
  av_legend(t, "path", "Matching");
  av_legend(t, "done", "Tour");
  const AvJson *list = av_get(input, "points");
  const int n = av_len(list);
  Pair *points = AV_NEW(Pair, n);
  for (int p = 0; p < n; p++) {
    const AvJson *point = av_at(list, p);
    points[p] = (Pair){(int)av_at_int(point, 0), (int)av_at_int(point, 1)};
  }
  const int size = (int)av_get_int(input, "size");
  AvGraph *g = av_empty_graph(t, "g", false, NULL);
  for (int p = 0; p < n; p++) {
    av_graph_add_node_xy(g, av_format("%c", (char)('A' + p)), 0.05 + 0.9 * points[p].first / size,
                         0.05 + 0.9 * points[p].second / size);
  }
  av_note(t, "Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree");
  const Pairs tree = spanning_tree(points, n);
  int tree_weight = 0;
  int *degree = AV_NEW(int, n);
  for (int i = 0; i < tree.len; i++) {
    int a = tree.items[i].first;
    int b = tree.items[i].second;
    av_graph_add_edge(g, a, b, distance(points, a, b));
    av_graph_mark_edge(g, a, b, "tree");
    tree_weight += distance(points, a, b);
    degree[a]++;
    degree[b]++;
  }
  av_set(t, "tree", av_int(tree_weight));
  AvInts odd = {0};
  for (int p = 0; p < n; p++) {
    if (degree[p] % 2 == 1) av_push(&odd, p);
  }
  for (int i = 0; i < odd.len; i++) av_graph_mark_node(g, odd.items[i], "frontier");
  av_notef(t, "Step 2: %d points have odd degree. Pair them up as cheaply as possible (tried every pairing)", odd.len);
  const Pairs matching = best_matching(points, &odd);
  int matching_weight = 0;
  Pairs doubled = {0};  // tree edges that the matching uses a second time
  for (int i = 0; i < matching.len; i++) {
    int a = matching.items[i].first;
    int b = matching.items[i].second;
    const int d = distance(points, a, b);
    matching_weight += d;
    if (contains(&tree, a, b)) {
      av_graph_label_edge(g, a, b, av_format("%d x2", d));  // the tree edge is used twice
      av_push(&doubled, (Pair){a, b});
    } else {
      av_graph_add_edge(g, a, b, d);
      av_graph_mark_edge(g, a, b, "path");
    }
  }
  av_set(t, "matching", av_int(matching_weight));
  Pairs links = {0};
  for (int i = 0; i < tree.len; i++) av_push(&links, tree.items[i]);
  for (int i = 0; i < matching.len; i++) av_push(&links, matching.items[i]);
  const AvInts circuit = euler_circuit(n, &links);
  AvSymbolList *walk = av_symbol_list(t, "Euler tour");
  av_note(t, "Step 3: now every point has even degree, so one closed walk uses every edge once");
  for (int i = 0; i < circuit.len; i++) av_symbol_list_append(walk, av_graph_label(g, circuit.items[i]));
  av_note(t, "Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer");
  AvSymbolList *tour_list = av_symbol_list(t, "tour");
  bool *seen = AV_NEW(bool, n);
  AvInts tour = {0};
  for (int i = 0; i + 1 < circuit.len; i++) {
    const int p = circuit.items[i];
    if (!seen[p]) {
      seen[p] = true;
      av_push(&tour, p);
      av_symbol_list_append(tour_list, av_graph_label(g, p));
      av_graph_mark_node(g, p, "done");
    }
  }
  bool **in_tour = AV_NEW(bool *, n);
  for (int i = 0; i < n; i++) in_tour[i] = AV_NEW(bool, n);
  for (int i = 0; i < n; i++) {
    const int a = tour.items[i];
    const int b = tour.items[(i + 1) % n];
    in_tour[a][b] = true;
    in_tour[b][a] = true;
  }
  const int drawn_count = av_graph_edge_count(g);
  AvEdge *drawn = AV_NEW(AvEdge, drawn_count);
  for (int k = 0; k < drawn_count; k++) drawn[k] = av_graph_edge(g, k);
  for (int k = 0; k < drawn_count; k++) {
    const AvEdge e = drawn[k];
    if (in_tour[e.u][e.v]) {
      in_tour[e.u][e.v] = false;  // drawn already
      in_tour[e.v][e.u] = false;
      av_graph_mark_edge(g, e.u, e.v, "done");
      if (contains(&doubled, e.u, e.v)) av_graph_label_edge(g, e.u, e.v, NULL);
    } else {
      av_graph_remove_edge(g, e.u, e.v);
    }
  }
  for (int i = 0; i < n; i++) {
    const int a = tour.items[i];
    const int b = tour.items[(i + 1) % n];
    if (in_tour[a][b]) {
      in_tour[a][b] = false;
      in_tour[b][a] = false;
      av_graph_add_edge(g, a, b, distance(points, a, b));
      av_graph_mark_edge(g, a, b, "done");
    }
  }
  const int length = tour_length(points, tour.items, tour.len);
  av_set(t, "tour", av_int(length));
  const int best = shortest_tour(points, n);
  av_set(t, "shortest tour", av_int(best));
  av_notef(t,
           "The tree weighs at most the shortest tour (%d), the matching at most half of it, so the tour, %d, is at "
           "most 1.5 times the shortest. Trying every order: ratio %s",
           best, length, decimal((double)length / best));
}

static void run(const AvJson *input, AvTracer *t) {
  const char *problem = av_get_str(input, "problem");
  if (strcmp(problem, "vertex cover") == 0) {
    vertex_cover(input, t);
  } else if (strcmp(problem, "set cover") == 0) {
    set_cover(input, t);
  } else {
    christofides(input, t);
  }
}

ALGOVIZ_TOPIC("graphs/approximation-algorithms", run);
