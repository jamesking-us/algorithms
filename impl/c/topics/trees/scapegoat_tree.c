// A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// The largest h with 1.5^h <= size: no key may be deeper than this. Worked in whole numbers, as 3^h <= size * 2^h.
static int depth_limit(int size) {
  int h = 0;
  long long threes = 1;
  long long twos = 1;
  while (threes * 3 <= size * twos * 2) {
    threes *= 3;
    twos *= 2;
    h++;
  }
  return h;
}

// Keys in a binary search tree that stores nothing in its nodes but the keys.
//
// With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of
// the keys under it. Inserting walks down as in any search tree. If the new key ends deeper
// than log base 3/2 of the number of keys, some node on the way down must be unbalanced:
// walking back up and counting subtree sizes finds one, the scapegoat, and its whole
// subtree is rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill
// the array below the tree; the middle one becomes the top and each half is rebuilt the
// same way.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvArray *order;
  int capacity;
  AvNode *root;
  int size;
} ScapegoatTree;

static ScapegoatTree scapegoat_tree_new(AvTracer *t, int capacity) {
  ScapegoatTree tree = {t, NULL, NULL, capacity, NULL, 0};
  tree.nodes = av_nodes(t, "tree", "tree");
  tree.order = av_array(t, "keys", AV_NEW(int, capacity), capacity);
  av_array_extent(tree.order, 0, tree.capacity);
  return tree;
}

// Is the key in the tree? The search of any binary search tree.
static bool contains(ScapegoatTree *tree, int key) {
  AvNode *cur = tree->root;
  bool found = false;
  while (cur != NULL && !found) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    const int here = av_node_value(cur);
    if (key == here) {
      found = true;
    } else if (key < here) {
      cur = av_node_left(cur);
    } else {
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

// The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it.
static int count(const AvNode *node) {
  if (node == NULL) return 0;
  return 1 + count(av_node_left(node)) + count(av_node_right(node));
}

// An in-order walk that writes each key into the array and unlinks its node.
static void flatten(ScapegoatTree *tree, AvNode *node, NodeList *flat) {
  AvNode *left = av_node_left(node);
  AvNode *right = av_node_right(node);
  if (left != NULL) {
    av_node_set_left(node, NULL);
    flatten(tree, left, flat);
  }
  av_array_set(tree->order, flat->len, av_node_peek(node));
  av_push(flat, node);
  if (right != NULL) {
    av_node_set_right(node, NULL);
    flatten(tree, right, flat);
  }
}

// The middle key of flat[lo..hi] on top, and each half built the same way below it.
static AvNode *build(ScapegoatTree *tree, const NodeList *flat, int lo, int hi) {
  if (lo > hi) return NULL;
  av_array_range(tree->order, "part", lo, hi);
  const int mid = (lo + hi) / 2;
  AvNode *node = flat->items[mid];
  AvNode *left = build(tree, flat, lo, mid - 1);
  if (left != NULL) av_node_set_left(node, left);
  AvNode *right = build(tree, flat, mid + 1, hi);
  if (right != NULL) av_node_set_right(node, right);
  return node;
}

// Take the subtree under `top` apart into a row of keys in order, then build it again, perfectly balanced.
static void rebuild(ScapegoatTree *tree, AvNode *top, AvNode *above, int size) {
  const bool on_left = above != NULL && av_node_left(above) == top;
  if (above != NULL) {
    if (on_left) {
      av_node_set_left(above, NULL);
    } else {
      av_node_set_right(above, NULL);
    }
  }
  NodeList flat = {0};
  flatten(tree, top, &flat);
  AvNode *new_top = build(tree, &flat, 0, size - 1);
  av_array_range(tree->order, "part", 1, 0);
  av_node_mark(top, "idle");
  if (above == NULL) {
    tree->root = new_top;
    av_nodes_pointer(tree->nodes, "root", tree->root);
  } else if (on_left) {
    av_node_set_left(above, new_top);
  } else {
    av_node_set_right(above, new_top);
  }
  av_array_extent(tree->order, 0, tree->capacity);
}

// Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size.
static void find_scapegoat(ScapegoatTree *tree, AvNode *node, const NodeList *path) {
  AvNode *child = node;
  int child_size = 1;
  for (int k = path->len - 1; k >= 0; k--) {
    AvNode *parent = path->items[k];
    AvNode *sibling = av_node_left(parent) == child ? av_node_right(parent) : av_node_left(parent);
    const int parent_size = child_size + count(sibling) + 1;
    av_node_note(parent, av_format("n=%d", parent_size));
    if (3 * child_size > 2 * parent_size) {
      av_notef(tree->t, "%d is the scapegoat: %d of the %d keys under it are on one side, more than 2/3",
               av_node_peek(parent), child_size, parent_size);
      av_node_mark(parent, "pivot");
      AvNode *above = k > 0 ? path->items[k - 1] : NULL;
      rebuild(tree, parent, above, parent_size);
      for (int j = k; j < path->len; j++) av_node_note(path->items[j], "");
      return;
    }
    child = parent;
    child_size = parent_size;
  }
}

// Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there.
static bool insert(ScapegoatTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = av_nodes_create(tree->nodes, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    tree->size = 1;
    av_set(tree->t, "size", av_int(tree->size));
    return true;
  }
  NodeList path = {0};
  AvNode *node = NULL;
  AvNode *cur = tree->root;
  while (node == NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    const int here = av_node_value(cur);
    if (key == here) {
      av_nodes_drop(tree->nodes, "cur");
      return false;
    }
    av_push(&path, cur);
    if (key < here) {
      if (av_node_left(cur) == NULL) {
        node = av_nodes_create(tree->nodes, key);
        av_node_set_left(cur, node);
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_right(cur) == NULL) {
        node = av_nodes_create(tree->nodes, key);
        av_node_set_right(cur, node);
      }
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
  tree->size++;
  const int depth = path.len;
  const int limit = depth_limit(tree->size);
  av_set(tree->t, "size", av_int(tree->size));
  av_set(tree->t, "depth", av_int(depth));
  av_set(tree->t, "depth limit", av_int(limit));
  if (depth > limit) {
    av_notef(tree->t, "%d is at depth %d, deeper than %d, the limit for %d keys: find a scapegoat", key, depth, limit,
             tree->size);
    find_scapegoat(tree, node, &path);
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Scapegoat");
  const AvJson *operations = av_get(input, "operations");
  int inserts = 0;
  for (int k = 0; k < av_len(operations); k++) {
    if (strcmp(av_at_str(av_at(operations, k), 0), "insert") == 0) inserts++;
  }
  ScapegoatTree tree = scapegoat_tree_new(t, inserts > 1 ? inserts : 1);
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    int key = (int)av_at_int(av_at(operations, k), 1);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, key);
    } else if (strcmp(name, "contains") == 0) {
      contains(&tree, key);
    }
  }
}

ALGOVIZ_TOPIC("trees/scapegoat-tree", run);
