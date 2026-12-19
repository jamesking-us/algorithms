// Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.
#include "algoviz/topic.h"

enum { NONE = -1 };

// Builds the centroid tree of a tree.
//
// A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
// total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
// centroid tree: its root is the first centroid and the children of a centroid are the
// centroids of the pieces it left. Every piece is at most half the size of the one before,
// so the centroid tree is at most log2(n) + 1 levels deep.
typedef struct {
  AvTracer *t;
  AvGraph *tree;
  int n;
  bool *removed;
  int *size;
  AvNodes *centroids;
  AvInts order;  // the centroids in the order they are found
} CentroidDecomposition;

// The size of u's subtree within its piece, with the piece hung from the node the search began at.
static int sizes(CentroidDecomposition *cd, int u, int parent) {
  cd->size[u] = 1;
  for (int k = 0; k < av_graph_degree(cd->tree, u); k++) {
    int v = av_graph_neighbor(cd->tree, u, k);
    if (v != parent && !cd->removed[v]) {
      cd->size[u] += sizes(cd, v, u);
    }
  }
  av_graph_set_value(cd->tree, u, cd->size[u]);
  return cd->size[u];
}

// Walk from the entry towards a part of more than total / 2 nodes until there is none.
static int find(CentroidDecomposition *cd, int entry, int total) {
  int u = entry;
  int came_from = NONE;
  AvInts walked = {0};
  av_push(&walked, u);
  av_graph_mark_node(cd->tree, u, "active");
  while (true) {
    int heavier = NONE;
    for (int k = 0; k < av_graph_degree(cd->tree, u); k++) {
      int v = av_graph_neighbor(cd->tree, u, k);
      if (heavier == NONE && v != came_from && !cd->removed[v] && 2 * cd->size[v] > total) {
        heavier = v;
      }
    }
    if (heavier == NONE) {
      break;  // every part below u is at most half, and so is the part above: total - size[u] < total / 2
    }
    came_from = u;
    u = heavier;
    av_push(&walked, u);
    av_graph_mark_node(cd->tree, u, "active");
  }
  for (int k = 0; k + 1 < walked.len; ++k) {
    av_graph_mark_node(cd->tree, walked.items[k], "idle");
  }
  return u;
}

// The centroid tree of the piece that contains `entry`, hung from `above` on `field`.
static AvNode *decompose(CentroidDecomposition *cd, int entry, AvNode *above, const char *field) {
  int total = sizes(cd, entry, NONE);
  if (total > 1) {
    av_notef(cd->t, "A piece of %d nodes: from %s, step towards any part of more than %d", total,
             av_graph_label(cd->tree, entry), total / 2);
  }
  int centroid = find(cd, entry, total);
  cd->removed[centroid] = true;
  av_push(&cd->order, centroid);
  av_graph_mark_node(cd->tree, centroid, "done");
  AvNode *node = av_nodes_create_label(cd->centroids, centroid, av_graph_label(cd->tree, centroid));
  if (above != NULL) {
    av_node_set_child(above, field, node);
  }
  AvInts pieces = {0};
  for (int k = 0; k < av_graph_degree(cd->tree, centroid); k++) {
    int v = av_graph_neighbor(cd->tree, centroid, k);
    if (!cd->removed[v]) {
      av_push(&pieces, v);
    }
  }
  for (int k = 0; k < pieces.len; k++) {
    av_graph_mark_edge(cd->tree, centroid, pieces.items[k], "rejected");  // removing the centroid cuts its edges
  }
  if (pieces.len > 0) {
    const int count = pieces.len;
    av_notef(cd->t, "Remove %s: %d%s left, none bigger than %d", av_graph_label(cd->tree, centroid), count,
             count > 1 ? " pieces" : " piece", total / 2);
  }
  for (int k = 0; k < pieces.len; ++k) {
    decompose(cd, pieces.items[k], node, av_format("%d", k));
  }
  return node;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *tree = av_graph(t, "tree", av_get(input, "tree"), NULL);
  int n = av_graph_size(tree);
  CentroidDecomposition cd = {t, tree, n, AV_NEW(bool, n), AV_NEW(int, n), NULL, {0}};
  cd.centroids = av_nodes(t, "centroid tree", "tree");
  av_legend(t, "done", "Removed centroid");
  av_legend(t, "rejected", "Cut");
  decompose(&cd, (int)av_get_int(input, "start"), NULL, "");
}

ALGOVIZ_TOPIC("trees/centroid-decomposition", run);
