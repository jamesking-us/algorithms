// Disjoint sets (union-find): a forest in which each tree is one set, named by its root.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  bool by_size;
  bool compress;
  AvNode **elements;
  int *sizes;  // elements in the tree under each root; stale for other nodes
} UnionFind;

// Elements 0..count-1, each alone in its own set. The flags switch the optimisations.
static UnionFind union_find(AvTracer *t, int count, bool by_size, bool compress) {
  UnionFind sets = {t, av_nodes(t, "sets", "tree"), by_size, compress, AV_NEW(AvNode *, count), AV_NEW(int, count)};
  for (int x = 0; x < count; ++x) {
    sets.elements[x] = av_nodes_create(sets.nodes, x);
    sets.sizes[x] = 1;
  }
  return sets;
}

// The root of the tree that holds x. Two elements are in one set if their roots match.
static int find(UnionFind *sets, int x) {
  AvNode *cur = sets->elements[x];
  av_nodes_pointer(sets->nodes, "cur", cur);
  while (av_node_parent(cur) != NULL) {
    cur = av_node_parent(cur);
    av_nodes_pointer(sets->nodes, "cur", cur);
  }
  AvNode *root = cur;
  if (sets->compress) {
    // Path compression: point every node that was passed straight at the root.
    AvNode *node = sets->elements[x];
    while (node != root && av_node_parent(node) != root) {
      AvNode *above = av_node_parent(node);
      av_node_set_parent(node, root);
      node = above;
    }
  }
  av_nodes_drop(sets->nodes, "cur");
  return av_node_peek(root);
}

// Merge the sets that hold a and b. Returns false if they were already one set.
// (`union` is a keyword in C, so the operation is called `unite` here.)
static bool unite(UnionFind *sets, int a, int b) {
  int root_a = find(sets, a);
  int root_b = find(sets, b);
  if (root_a == root_b) {
    av_notef(sets->t, "%d and %d have the same root: they are already in one set", a, b);
    return false;
  }
  int small = root_a;  // without union by size, a's tree always goes under b's
  int large = root_b;
  if (sets->by_size) {
    if (sets->sizes[root_a] > sets->sizes[root_b]) {
      small = root_b;
      large = root_a;
    }
    av_notef(sets->t, "Union by size: root %d (size %d) goes under root %d (size %d)", small, sets->sizes[small],
             large, sets->sizes[large]);
  }
  av_node_set_parent(sets->elements[small], sets->elements[large]);
  sets->sizes[large] += sets->sizes[small];
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int count = (int)av_get_int(input, "size");
  UnionFind sets =
      union_find(t, count, av_get_bool(input, "union_by_size"), av_get_bool(input, "path_compression"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int a = (int)av_at_int(operation, 1);
    if (strcmp(name, "union") == 0) {
      int b = (int)av_at_int(operation, 2);
      av_notef(t, "Union %d and %d", a, b);
      unite(&sets, a, b);
    } else if (strcmp(name, "find") == 0) {
      av_notef(t, "Find %d", a);
      find(&sets, a);
    }
  }
}

ALGOVIZ_TOPIC("hashing/union-find", run);
