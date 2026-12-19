// A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// Keys in a 2-3 tree.
//
// A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys
// and three children. Child i holds the keys between key i - 1 and key i. A new key goes
// into a leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it
// splits into two 2-nodes and pushes its middle key up into its parent, which may split in
// turn. Only a split of the root makes the tree taller, by one level at the top.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  int height;
} TwoThreeTree;

// The keys of a node, as a vector of its own.
static AvInts keys_of(const AvNode *node) {
  AvInts keys = {0};
  for (int i = 0; i < av_node_key_count(node); i++) av_push(&keys, av_node_peek_key(node, i));
  return keys;
}

// The children of a node, as a list of its own.
static NodeList children_of(const AvNode *node) {
  NodeList children = {0};
  for (int i = 0; i < av_node_child_count(node); i++) av_push(&children, av_node_child_at(node, i));
  return children;
}

// The position in `node` of the first key that is not less than `key`: which child to follow.
static int find(AvNode *node, int key) {
  int i = 0;
  while (i < av_node_key_count(node) && av_node_key(node, i) < key) {
    i++;
  }
  return i;
}

static void grow(TwoThreeTree *tree) {
  tree->height++;
  av_set(tree->t, "height", av_int(tree->height));
}

// Split the 4-node `node` into two 2-nodes and push its middle key up. Returns the node above.
static AvNode *split(TwoThreeTree *tree, AvNode *node, NodeList *path) {
  const int small = av_node_peek_key(node, 0);
  const int middle = av_node_peek_key(node, 1);
  const int large = av_node_peek_key(node, 2);
  NodeList children = children_of(node);
  av_notef(tree->t, "[%d, %d, %d] is a 4-node: push %d up, keep %d and %d as two 2-nodes", small, middle, large, middle,
           small, large);
  AvNode *right = av_nodes_create_keys(tree->nodes, &large, 1);
  AvNode *above = NULL;
  if (path->len == 0) {
    // The root itself split: a new root above it, and every leaf is one level deeper.
    above = av_nodes_create_keys(tree->nodes, &middle, 1);
    av_node_set_children(above, ((AvNode *[]){node, right}), 2);
    tree->root = above;
    av_nodes_pointer(tree->nodes, "root", tree->root);
    grow(tree);
  } else {
    above = av_pop(path);
    NodeList above_children = children_of(above);
    int slot = 0;
    while (above_children.items[slot] != node) slot++;
    AvInts above_keys = keys_of(above);
    av_insert(&above_keys, slot, middle);
    av_node_set_keys(above, above_keys.items, above_keys.len);
    av_insert(&above_children, slot + 1, right);
    av_node_set_children(above, above_children.items, above_children.len);
  }
  if (children.len > 0) {
    av_node_set_children(right, ((AvNode *[]){children.items[2], children.items[3]}), 2);
    av_node_set_children(node, ((AvNode *[]){children.items[0], children.items[1]}), 2);
  }
  av_node_set_keys(node, &small, 1);
  return above;
}

// Is the key in the tree? One node on each level is read.
static bool contains(TwoThreeTree *tree, int key) {
  AvNode *node = tree->root;
  bool found = false;
  while (node != NULL && !found) {
    av_nodes_pointer(tree->nodes, "cur", node);
    int i = find(node, key);
    if (i < av_node_key_count(node) && av_node_peek_key(node, i) == key) {
      found = true;
    } else if (av_node_child_count(node) == 0) {
      node = NULL;
    } else {
      node = av_node_child_at(node, i);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

// Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there.
static bool insert(TwoThreeTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = av_nodes_create_keys(tree->nodes, &key, 1);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    grow(tree);
    return true;
  }
  // Walk down to a leaf, remembering the nodes passed.
  NodeList path = {0};
  AvNode *node = tree->root;
  int i = 0;
  while (true) {
    av_nodes_pointer(tree->nodes, "cur", node);
    i = find(node, key);
    if (i < av_node_key_count(node) && av_node_peek_key(node, i) == key) {
      av_nodes_drop(tree->nodes, "cur");
      return false;
    }
    if (av_node_child_count(node) == 0) {
      break;
    }
    av_push(&path, node);
    node = av_node_child_at(node, i);
  }
  AvInts keys = keys_of(node);
  av_insert(&keys, i, key);
  av_node_set_keys(node, keys.items, keys.len);
  av_nodes_drop(tree->nodes, "cur");

  while (av_node_key_count(node) == 3) {
    node = split(tree, node, &path);
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  TwoThreeTree tree = {t, av_nodes(t, "tree", "tree"), NULL, 0};
  const AvJson *operations = av_get(input, "operations");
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

ALGOVIZ_TOPIC("trees/two-three-tree", run);
