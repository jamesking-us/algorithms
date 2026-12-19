// A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodePath;

// Keys in a B-tree of a given order: the most children a node may have.
//
// A node holds at most `order - 1` keys in increasing order. A node that is not a leaf
// has one more child than it has keys: child `i` holds the keys that lie between key
// `i - 1` and key `i`. Every leaf is at the same depth.
typedef struct {
  AvTracer *t;
  int order;
  AvNodes *nodes;
  AvNode *root;
} BTree;

// The position in `node` of the first key that is not less than `key`.
static int find(AvNode *node, int key) {
  int i = 0;
  while (i < av_node_key_count(node) && av_node_key(node, i) < key) {
    i++;
  }
  return i;
}

// Is the key in the tree? One node on each level is read.
static bool contains(BTree *tree, int key) {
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

// The keys of a node, as a vector of its own.
static AvInts keys_of(const AvNode *node) {
  AvInts keys = {0};
  for (int i = 0; i < av_node_key_count(node); i++) av_push(&keys, av_node_peek_key(node, i));
  return keys;
}

// The children of a node, as a vector of its own.
static NodePath children_of(const AvNode *node) {
  NodePath children = {0};
  for (int i = 0; i < av_node_child_count(node); i++) av_push(&children, av_node_child_at(node, i));
  return children;
}

// Move the middle key of `node` up and the keys after it to a new node. Returns the node above.
static AvNode *split(BTree *tree, AvNode *node, NodePath *path, AvInts *slots) {
  AvInts keys = keys_of(node);
  NodePath children = children_of(node);
  int middle = (tree->order - 1) / 2;
  av_notef(tree->t, "%d keys are one too many: move %d up and split the rest around it", tree->order,
           keys.items[middle]);
  AvNode *right = av_nodes_create_keys(tree->nodes, keys.items + middle + 1, keys.len - middle - 1);
  AvNode *above = NULL;
  if (path->len == 0) {
    // The root itself was split: the tree grows a level, at the top.
    above = av_nodes_create_keys(tree->nodes, &keys.items[middle], 1);
    av_node_set_children(above, ((AvNode *[]){node, right}), 2);
    tree->root = above;
    av_nodes_pointer(tree->nodes, "root", tree->root);
  } else {
    above = av_pop(path);
    int slot = av_pop(slots);
    AvInts above_keys = keys_of(above);
    av_insert(&above_keys, slot, keys.items[middle]);
    av_node_set_keys(above, above_keys.items, above_keys.len);
    NodePath above_children = children_of(above);
    av_insert(&above_children, slot + 1, right);
    av_node_set_children(above, above_children.items, above_children.len);
  }
  if (children.len > 0) {
    av_node_set_children(right, children.items + middle + 1, children.len - middle - 1);
    av_node_set_children(node, children.items, middle + 1);
  }
  av_node_set_keys(node, keys.items, middle);
  return above;
}

// Add a key to the leaf where it belongs, then split any node left too full. False if it was there.
static bool insert(BTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = av_nodes_create_keys(tree->nodes, &key, 1);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  // Walk down to a leaf, remembering each node passed and the child taken from it.
  NodePath path = {0};
  AvInts slots = {0};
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
    av_push(&slots, i);
    node = av_node_child_at(node, i);
  }
  AvInts keys = keys_of(node);
  av_insert(&keys, i, key);
  av_node_set_keys(node, keys.items, keys.len);
  av_nodes_drop(tree->nodes, "cur");

  // A node with `order` keys has one too many: split it, which may fill the node above.
  while (av_node_key_count(node) == tree->order) {
    node = split(tree, node, &path, &slots);
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int order = (int)av_get_int(input, "order");
  BTree tree = {t, order, av_nodes(t, "tree", "tree"), NULL};
  av_set(t, "order", av_int(order));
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

ALGOVIZ_TOPIC("trees/b-tree", run);
