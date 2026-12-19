// Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase.
#include "algoviz/topic.h"

// A bipartite graph whose first `left` nodes are the left side, and a matching in it.
// Every edge joins a left node to a right node. The matching starts empty.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  int left;
  AvInts *adj;  // the right nodes beside each left node
  int *mate;    // the node each node is matched with, or -1 if it is free
  int *layer;   // the node's layer in this phase, or -1 if it has none or is used up
  int size;
} Matching;

static Matching make_matching(AvGraph *g, AvTracer *t, int left) {
  int n = av_graph_size(g);
  Matching m = {g, t, left, AV_NEW(AvInts, left), AV_NEW(int, n), AV_NEW(int, n), 0};
  for (int x = 0; x < n; x++) {
    m.mate[x] = -1;
    m.layer[x] = -1;
  }
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    int lo = edge.u < edge.v ? edge.u : edge.v;
    int hi = edge.u < edge.v ? edge.v : edge.u;
    av_push(&m.adj[lo], hi);
  }
  return m;
}

// Breadth-first search from every free left node at once.
//
// It goes right along edges outside the matching and comes back left along edges in it,
// one layer at a time, and stops at the first layer that holds a free right node.
// Returns whether there is one: if so, the layers contain every shortest augmenting path.
static bool find_layers(Matching *m) {
  AvGraph *g = m->g;
  const int n = av_graph_size(g);
  bool *shown = AV_NEW(bool, n);
  for (int x = 0; x < n; x++) {
    shown[x] = m->layer[x] != -1;
  }
  for (int x = 0; x < n; x++) m->layer[x] = -1;
  AvInts frontier = {0};
  for (int u = 0; u < m->left; u++) {
    if (m->mate[u] == -1) {
      m->layer[u] = 0;
      av_graph_set_value(g, u, 0);
      av_push(&frontier, u);
    }
  }

  bool found = false;
  int depth = 0;
  AvInts reached = {0};  // the matched right nodes of the next layer
  while (frontier.len > 0 && !found) {
    reached.len = 0;
    for (int i = 0; i < frontier.len; i++) {
      int u = frontier.items[i];
      for (int j = 0; j < m->adj[u].len; j++) {
        int v = m->adj[u].items[j];
        if (m->layer[v] == -1) {
          av_graph_inspect(g, u, v);
          m->layer[v] = depth + 1;
          av_graph_set_value(g, v, depth + 1);
          if (m->mate[v] == -1) {
            found = true;
          } else {
            av_push(&reached, v);
          }
        }
      }
    }
    frontier.len = 0;
    if (!found) {
      for (int i = 0; i < reached.len; i++) {
        int v = reached.items[i];
        int u = m->mate[v];  // the only way on from a matched right node is back along its matched edge
        av_graph_inspect(g, v, u);
        m->layer[u] = depth + 2;
        av_graph_set_value(g, u, depth + 2);
        av_push(&frontier, u);
      }
    }
    depth += 2;
  }

  for (int x = 0; x < n; x++) {
    if (shown[x] && m->layer[x] == -1) {
      av_graph_clear_value(g, x);
    }
  }
  return found;
}

// Take x out of the layers: no other path of this phase may pass through it.
static void use(Matching *m, int x) {
  m->layer[x] = -1;
  av_graph_clear_value(m->g, x);
}

// Depth-first search from left node u for a free right node, gaining one layer at every step.
//
// On the way back, every edge of the path changes sides: u takes the right node it
// stepped to, and that node's old partner has already taken another.
static bool augment(Matching *m, int u) {
  AvGraph *g = m->g;
  av_enter_with(m->t, "augment", {"node", av_str(av_graph_label(g, u))});
  for (int j = 0; j < m->adj[u].len; j++) {
    int v = m->adj[u].items[j];
    if (m->layer[v] == m->layer[u] + 1) {
      av_graph_mark_edge(g, u, v, "tree");
      int partner = m->mate[v];
      if (partner == -1) {
        av_graph_mark_node(g, v, "done");  // a free right node: the path ends here
      }
      // A matched right node leads on only along its matched edge, and only to the next layer.
      if (partner == -1 || (m->layer[partner] == m->layer[v] + 1 && augment(m, partner))) {
        if (partner != -1) {
          av_graph_mark_edge(g, partner, v, "idle");  // no longer in the matching
        }
        m->mate[u] = v;
        m->mate[v] = u;
        av_graph_mark_edge(g, u, v, "path");
        use(m, v);
        use(m, u);
        av_exit(m->t);
        return true;
      }
      av_graph_mark_edge(g, u, v, "idle");
      use(m, v);  // nothing beyond v: no later search needs to try it
    }
  }
  use(m, u);
  av_exit(m->t);
  return false;
}

// Run phases until no augmenting path is left. Returns the number of phases.
static int grow(Matching *m) {
  int phases = 0;
  av_set(m->t, "matched", av_int(0));
  while (find_layers(m)) {
    phases++;
    av_set(m->t, "phase", av_int(phases));
    for (int u = 0; u < m->left; u++) {
      if (m->mate[u] == -1 && augment(m, u)) {
        av_graph_mark_node(m->g, u, "done");
        m->size++;
        av_set(m->t, "matched", av_int(m->size));
      }
    }
  }
  return phases;
}

// The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none.
static const char *names(const Matching *m, const AvInts *nodes) {
  if (nodes->len == 0) {
    return "nothing";
  }
  const char *text = av_graph_label(m->g, nodes->items[0]);
  for (int k = 1; k < nodes->len; k++) {
    text = av_format("%s%s%s", text, k + 1 == nodes->len ? " and " : ", ", av_graph_label(m->g, nodes->items[k]));
  }
  return text;
}

// Say why the matching cannot grow. Returns the left nodes the last search reached.
// If some left node is free, those nodes have fewer neighbours than there are of them.
static AvInts explain(Matching *m) {
  AvInts crowd = {0};
  for (int u = 0; u < m->left; u++) {
    if (m->layer[u] != -1) {
      av_push(&crowd, u);
    }
  }
  if (crowd.len == 0) {
    if (2 * m->left == av_graph_size(m->g)) {
      av_note(m->t, "Every node is matched: the matching is perfect");
    } else {
      av_note(m->t, "Every left node is matched, so no larger matching exists");
    }
    return crowd;
  }
  AvInts beside = {0};
  for (int v = m->left; v < av_graph_size(m->g); v++) {
    if (m->layer[v] != -1) {
      av_push(&beside, v);
    }
  }
  for (int k = 0; k < crowd.len; k++) {
    av_graph_mark_node(m->g, crowd.items[k], "target");
  }
  av_notef(m->t,
           "No free right node can be reached, so no larger matching exists. On the left, %s can be matched only with "
           "%s: %d into %d does not go",
           names(m, &crowd), names(m, &beside), crowd.len, beside.len);
  return crowd;
}

typedef struct {
  int *mate;     // each node's partner, or -1 if it has none
  int phases;    // how many phases it took
  AvInts crowd;  // the left set that shows the matching is maximum
} Result;

static Result maximum_matching(AvGraph *g, AvTracer *t, int left) {
  Matching matching = make_matching(g, t, left);
  int phases = grow(&matching);
  AvInts crowd = explain(&matching);
  return (Result){matching.mate, phases, crowd};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  maximum_matching(g, t, (int)av_get_int(input, "left"));
}

ALGOVIZ_TOPIC("graphs/hopcroft-karp-matching", run);
