// An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.
//
// size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
// The keys smaller than a node's key within its subtree are exactly those in its left
// subtree, so size(node.left) says where the node's key stands among them.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  AvInts sizes;     // the subtree size of each node, by node id
  NodeList marked;  // nodes the last operation marked
} OrderStatisticTree;

static int size(const OrderStatisticTree *tree, const AvNode *node) {
  return node == NULL ? 0 : tree->sizes.items[av_node_id(node)];
}

static void set_size(OrderStatisticTree *tree, AvNode *node, int size) {
  tree->sizes.items[av_node_id(node)] = size;
  av_node_note(node, av_format("s=%d", size));
}

static AvNode *create(OrderStatisticTree *tree, int key) {
  AvNode *node = av_nodes_create(tree->nodes, key);
  av_push(&tree->sizes, 1);
  av_node_note(node, "s=1");
  return node;
}

static void mark(OrderStatisticTree *tree, AvNode *node, const char *state) {
  av_node_mark(node, state);
  av_push(&tree->marked, node);
}

static void clear_marks(OrderStatisticTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "idle");
  }
  tree->marked.len = 0;
}

// Add a key as a new leaf, then add one to the size of every node above it. False if it was there.
static bool insert(OrderStatisticTree *tree, int key) {
  clear_marks(tree);
  if (tree->root == NULL) {
    tree->root = create(tree, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  NodeList path = {0};
  AvNode *cur = tree->root;
  while (cur != NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
      av_notef(tree->t, "%d is already stored: nothing changes", key);
      av_nodes_drop(tree->nodes, "cur");
      return false;
    }
    av_push(&path, cur);
    cur = key < here ? av_node_left(cur) : av_node_right(cur);
  }
  AvNode *node = create(tree, key);
  if (key < av_node_peek(av_last(&path))) {
    av_node_set_left(av_last(&path), node);
  } else {
    av_node_set_right(av_last(&path), node);
  }
  av_nodes_pointer(tree->nodes, "cur", node);
  // Each node on the path now has one more key below it.
  for (int k = path.len - 1; k >= 0; k--) {
    AvNode *above = path.items[k];
    av_nodes_pointer(tree->nodes, "cur", above);
    set_size(tree, above, size(tree, above) + 1);
  }
  av_nodes_drop(tree->nodes, "cur");
  return true;
}

// The k-th smallest key, counting from 1, or -1 if there are fewer than k keys.
static int select_kth(OrderStatisticTree *tree, int k) {
  clear_marks(tree);
  if (k < 1 || k > size(tree, tree->root)) {
    av_notef(tree->t, "There are %d keys: no key is number %d", size(tree, tree->root), k);
    return -1;
  }
  av_set(tree->t, "k", av_int(k));
  AvNode *cur = tree->root;
  while (true) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int smaller = size(tree, av_node_left(cur));  // keys below cur that are smaller than cur's key
    if (k <= smaller) {
      mark(tree, cur, "rejected");  // this key and all to its right are too large
      cur = av_node_left(cur);
    } else if (k == smaller + 1) {
      break;
    } else {
      if (av_node_left(cur) != NULL) {
        mark(tree, av_node_left(cur), "visited");
      }
      mark(tree, cur, "visited");
      k -= smaller + 1;  // skip this node and its left subtree
      av_set(tree->t, "k", av_int(k));
      cur = av_node_right(cur);
    }
  }
  int key = av_node_value(cur);
  mark(tree, cur, "path");
  av_nodes_drop(tree->nodes, "cur");
  return key;
}

// The key's position in sorted order, counting from 1: one more than the number of smaller keys stored.
static int rank(OrderStatisticTree *tree, int key) {
  clear_marks(tree);
  int smaller = 0;
  av_set(tree->t, "smaller", av_int(smaller));
  bool found = false;
  AvNode *cur = tree->root;
  while (cur != NULL && !found) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key < here) {
      mark(tree, cur, "rejected");
      cur = av_node_left(cur);
    } else {
      if (av_node_left(cur) != NULL) {
        mark(tree, av_node_left(cur), "visited");
      }
      smaller += size(tree, av_node_left(cur));  // the whole left subtree is smaller
      if (key == here) {
        mark(tree, cur, "path");
        found = true;
      } else {
        mark(tree, cur, "visited");
        smaller += 1;
        cur = av_node_right(cur);
      }
      av_set(tree->t, "smaller", av_int(smaller));
    }
  }
  if (tree->root != NULL) {
    av_nodes_drop(tree->nodes, "cur");
  }
  if (found) {
    av_notef(tree->t, "%d is number %d in sorted order", key, smaller + 1);
  } else {
    av_notef(tree->t, "%d is not stored. %d keys are smaller, so it would be number %d", key, smaller, smaller + 1);
  }
  return smaller + 1;
}

static void run(const AvJson *input, AvTracer *t) {
  OrderStatisticTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}, {0}};
  av_legend(t, "visited", "Counted as smaller");
  av_legend(t, "rejected", "Larger");
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    int argument = (int)av_at_int(av_at(operations, k), 1);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, argument);
    } else if (strcmp(name, "select") == 0) {
      select_kth(&tree, argument);
    } else if (strcmp(name, "rank") == 0) {
      rank(&tree, argument);
    }
  }
}

ALGOVIZ_TOPIC("trees/order-statistic-tree", run);
