// Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.
#include "algoviz/topic.h"

enum { MAX_ROUNDS = 10 };
// How the communities are coloured at the end.
static const char *const COLOURS[] = {"done", "path", "visited", "pivot", "frontier", "target"};
enum { COLOUR_COUNT = 6 };

// The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours.
static AvInts most_common(AvGraph *g, const int *label, int u) {
  int *count = AV_NEW(int, av_graph_size(g));
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    count[label[v]]++;
  }
  int best = count[0];
  for (int l = 1; l < av_graph_size(g); ++l) {
    if (count[l] > best) best = count[l];
  }
  AvInts labels = {0};
  for (int l = 0; l < av_graph_size(g); ++l) {
    if (best > 0 && count[l] == best) {
      av_push(&labels, l);
    }
  }
  return labels;
}

// Whether every node already carries one of the labels most common among its neighbours. Untraced.
static bool settled(const AvGraph *g, const int *label) {
  const int n = av_graph_size(g);
  int *count = AV_NEW(int, n);
  for (int u = 0; u < n; ++u) {
    for (int l = 0; l < n; l++) count[l] = 0;
    for (int k = 0; k < av_graph_edge_count(g); k++) {
      AvEdge e = av_graph_edge(g, k);
      if (e.u == u) {
        count[label[e.v]]++;
      } else if (e.v == u) {
        count[label[e.u]]++;
      }
    }
    int best = count[0];
    for (int l = 1; l < n; ++l) {
      if (count[l] > best) best = count[l];
    }
    if (best > 0 && count[label[u]] < best) {
      return false;
    }
  }
  return true;
}

// Give each community a colour, in order of its lowest-numbered node.
static void colour_communities(AvGraph *g, AvTracer *t, const int *label) {
  AvInts seen = {0};
  for (int v = 0; v < av_graph_size(g); ++v) {
    if (!av_ints_contains(&seen, label[v])) {
      av_push(&seen, label[v]);
      if (seen.len <= COLOUR_COUNT) {
        av_legend(t, COLOURS[seen.len - 1], av_format("Community %d", seen.len));
      }
    }
    int k = av_ints_index(&seen, label[v]);
    if (k < COLOUR_COUNT) {
      av_graph_mark_node(g, v, COLOURS[k]);
    }
  }
  av_set(t, "communities", av_int(seen.len));
}

// Return a community label for every node of an undirected graph: the number of the node it came from.
static int *label_propagation(AvGraph *g, AvTracer *t, AvPrng *prng) {
  const int n = av_graph_size(g);
  const int m = av_graph_edge_count(g);
  int *label = AV_NEW(int, n);  // every node starts in a community of its own
  for (int v = 0; v < n; ++v) {
    label[v] = v;
    av_graph_set_value(g, v, v);
  }
  bool *inside = AV_NEW(bool, m);  // which edges are shown as joining two nodes of one community
  int *order = AV_NEW(int, n);
  for (int v = 0; v < n; ++v) {
    order[v] = v;
  }
  bool stable = false;
  for (int round = 1; round <= MAX_ROUNDS; ++round) {
    av_set(t, "round", av_int(round));
    av_prng_shuffle(prng, order, n);  // a fresh random order each round, so that no node always speaks last
    const char *names = "";
    for (int i = 0; i < n; ++i) {
      names = av_format("%s%s%s", names, i > 0 ? " " : "", av_graph_label(g, order[i]));
    }
    av_set(t, "order", av_str(names));
    for (int i = 0; i < n; i++) {
      int u = order[i];
      av_graph_mark_node(g, u, "active");
      AvInts best = most_common(g, label, u);
      if (best.len > 0) {
        // A tie is settled at random.
        int choice = best.len == 1 ? best.items[0] : best.items[av_prng_next_int(prng, best.len)];
        if (choice != label[u]) {
          label[u] = choice;
          av_graph_set_value(g, u, choice);
        }
      }
      av_graph_mark_node(g, u, "idle");
    }
    for (int k = 0; k < m; ++k) {
      AvEdge e = av_graph_edge(g, k);
      bool same = label[e.u] == label[e.v];
      if (inside[k] != same) {
        inside[k] = same;
        av_graph_mark_edge(g, e.u, e.v, same ? "tree" : "idle");
      }
    }
    if (settled(g, label)) {
      av_notef(t, "After round %d every node has a label that most of its neighbours share: stop", round);
      stable = true;
      break;
    }
  }
  if (!stable) {
    av_notef(t, "Still not settled after %d rounds: stop anyway", MAX_ROUNDS);
  }
  colour_communities(g, t, label);
  return label;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "Inside a community");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  label_propagation(g, t, &prng);
}

ALGOVIZ_TOPIC("graphs/label-propagation", run);
