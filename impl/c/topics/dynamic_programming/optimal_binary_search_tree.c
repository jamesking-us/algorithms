// Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.
#include "algoviz/topic.h"

static const char **labels(const int *keys, int n) {
  const char **out = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) out[k] = av_format("%d", keys[k]);
  return out;
}

// The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.
//
// The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
// counting the root as depth 1, costs d comparisons each time it is looked up.
typedef struct {
  const int *keys;
  const int *frequencies;
  int n;
  AvTracer *t;
  AvGrid *cost;   // cost[i][j]: the best tree for keys i..j
  AvGrid *roots;  // the key at the root of that tree
  int *root;      // the same root, as a position among the keys: root[i * n + j]
  AvNodes *tree;
} OptimalSearchTree;

static OptimalSearchTree make_tree(const int *keys, const int *frequencies, int n, AvTracer *t) {
  OptimalSearchTree o = {keys, frequencies, n, t, NULL, NULL, NULL, NULL};
  o.cost = av_table(t, "cost", labels(keys, n), n, labels(keys, n), n);
  o.roots = av_table(t, "root", labels(keys, n), n, labels(keys, n), n);
  o.root = AV_NEW(int, n * n);
  o.tree = av_nodes(t, "tree", "tree");
  return o;
}

// Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys.
static int fill(OptimalSearchTree *o) {
  const int n = o->n;
  if (n == 0) {
    return 0;
  }
  int *before = AV_NEW(int, n + 1);  // before[k]: the frequencies of the first k keys added up
  for (int k = 0; k < n; k++) {
    before[k + 1] = before[k] + o->frequencies[k];
    av_grid_set(o->cost, k, k, o->frequencies[k]);  // one key: it is the root, one comparison per search
    av_grid_set(o->roots, k, k, o->keys[k]);
    o->root[k * n + k] = k;
  }

  for (int length = 2; length <= n; length++) {
    av_set(o->t, "range length", av_int(length));
    for (int i = 0; i + length <= n; i++) {
      const int j = i + length - 1;
      int best = -1;
      for (int r = i; r <= j; r++) {  // try each key of the range as the root
        const int left = r > i ? av_grid_get(o->cost, i, r - 1) : 0;
        const int right = r < j ? av_grid_get(o->cost, r + 1, j) : 0;
        if (best == -1 || left + right < best) {  // on a tie the smaller key stays
          best = left + right;
          o->root[i * n + j] = r;
        }
      }
      // Under a root, every key of the range is one level deeper: one more comparison per search.
      av_grid_set(o->cost, i, j, best + before[j + 1] - before[i]);
      av_grid_set(o->roots, i, j, o->keys[o->root[i * n + j]]);
    }
  }
  av_set(o->t, "comparisons", av_int(av_grid_value(o->cost, 0, n - 1)));
  return av_grid_value(o->cost, 0, n - 1);
}

// Hang the best tree for keys i..j under `parent` (NULL for none): its root first, then the two sides of the root.
static void grow(OptimalSearchTree *o, int i, int j, AvNode *parent) {
  if (i > j) {
    return;
  }
  const int r = o->root[i * o->n + j];
  av_grid_mark(o->roots, i, j, "path");
  AvNode *node = av_nodes_create(o->tree, o->keys[r]);
  av_node_note(node, av_format("×%d", o->frequencies[r]));
  if (parent == NULL) {
    av_nodes_pointer(o->tree, "root", node);
  } else if (o->keys[r] < av_node_peek(parent)) {
    av_node_set_left(parent, node);
  } else {
    av_node_set_right(parent, node);
  }
  grow(o, i, r - 1, node);
  grow(o, r + 1, j, node);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *keys = av_get(input, "keys");
  OptimalSearchTree best = make_tree(av_as_ints(keys), av_as_ints(av_get(input, "frequencies")), av_len(keys), t);
  fill(&best);
  grow(&best, 0, av_len(keys) - 1, NULL);
}

ALGOVIZ_TOPIC("dynamic-programming/optimal-binary-search-tree", run);
