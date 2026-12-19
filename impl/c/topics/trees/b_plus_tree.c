// A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodePath;

// Keys in a B+ tree of a given order: the most children an internal node may have.
//
// A leaf holds at most `order - 1` keys and a link to the next leaf on its right. An
// internal node holds at most `order - 1` separators and one more child than separators:
// child `i` holds the keys from separator `i - 1` up to, but not including, separator `i`.
// Every key is in a leaf, and every leaf is at the same depth.
typedef struct {
  AvTracer *t;
  int order;
  AvNodes *nodes;
  AvNode *root;
  NodePath scanned;  // leaves still marked by the last range scan
} BPlusTree;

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

// The child of an internal node to follow for `key`: one past the last separator that is not greater.
static int child_for(AvNode *node, int key) {
  int i = 0;
  while (i < av_node_key_count(node) && key >= av_node_key(node, i)) {
    i++;
  }
  return i;
}

// The position in a leaf of the first key that is not less than `key`.
static int position(AvNode *leaf, int key) {
  int i = 0;
  while (i < av_node_key_count(leaf) && av_node_key(leaf, i) < key) {
    i++;
  }
  return i;
}

// Remove the marks the last range scan left on the leaves it read.
static void clear_scan(BPlusTree *tree) {
  for (int k = 0; k < tree->scanned.len; k++) {
    av_node_mark(tree->scanned.items[k], "idle");
  }
  tree->scanned.len = 0;
}

// Put `separator` and the new node `right` into the parent of `node`, just after it. Returns the parent.
static AvNode *add_above(BPlusTree *tree, AvNode *node, int separator, AvNode *right, NodePath *path, AvInts *slots) {
  if (path->len == 0) {
    // The root itself was split: the tree grows a level, at the top.
    AvNode *above = av_nodes_create_keys(tree->nodes, &separator, 1);
    av_node_set_children(above, ((AvNode *[]){node, right}), 2);
    tree->root = above;
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return above;
  }
  AvNode *above = av_pop(path);
  int slot = av_pop(slots);
  AvInts above_keys = keys_of(above);
  av_insert(&above_keys, slot, separator);
  av_node_set_keys(above, above_keys.items, above_keys.len);
  NodePath above_children = children_of(above);
  av_insert(&above_children, slot + 1, right);
  av_node_set_children(above, above_children.items, above_children.len);
  return above;
}

// Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above.
static AvNode *split_leaf(BPlusTree *tree, AvNode *leaf, NodePath *path, AvInts *slots) {
  AvInts keys = keys_of(leaf);
  int middle = tree->order / 2;
  av_notef(tree->t,
           "%d keys are one too many for a leaf: %d and the keys after it move to a new leaf, and a copy of %d goes up as the separator",
           tree->order, keys.items[middle], keys.items[middle]);
  AvNode *right = av_nodes_create_keys(tree->nodes, keys.items + middle, keys.len - middle);
  AvNode *above = add_above(tree, leaf, keys.items[middle], right, path, slots);
  if (av_node_next(leaf) != NULL) {
    av_node_set_next(right, av_node_next(leaf));
  }
  av_node_set_next(leaf, right);  // the new leaf takes its place in the chain
  av_node_set_keys(leaf, keys.items, middle);
  return above;
}

// MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above.
static AvNode *split_internal(BPlusTree *tree, AvNode *node, NodePath *path, AvInts *slots) {
  AvInts keys = keys_of(node);
  NodePath children = children_of(node);
  int middle = tree->order / 2;
  av_notef(tree->t, "%d separators are one too many: %d moves up, and the separators after it move to a new node",
           tree->order, keys.items[middle]);
  AvNode *right = av_nodes_create_keys(tree->nodes, keys.items + middle + 1, keys.len - middle - 1);
  AvNode *above = add_above(tree, node, keys.items[middle], right, path, slots);
  av_node_set_children(right, children.items + middle + 1, children.len - middle - 1);
  av_node_set_children(node, children.items, middle + 1);
  av_node_set_keys(node, keys.items, middle);
  return above;
}

// Is the key in the tree? The search always goes down to a leaf.
static bool contains(BPlusTree *tree, int key) {
  clear_scan(tree);
  if (tree->root == NULL) {
    return false;
  }
  AvNode *node = tree->root;
  av_nodes_pointer(tree->nodes, "cur", node);
  while (av_node_child_count(node) > 0) {
    int i = child_for(node, key);
    if (i > 0 && av_node_peek_key(node, i - 1) == key) {
      av_notef(tree->t, "%d is here only as a signpost: if the key is stored, it is in a leaf below, to the right",
               key);
    }
    node = av_node_child_at(node, i);
    av_nodes_pointer(tree->nodes, "cur", node);
  }
  int i = position(node, key);
  bool found = i < av_node_key_count(node) && av_node_peek_key(node, i) == key;
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

// Add a key to the leaf where it belongs, then split any node left too full. False if it was there.
static bool insert(BPlusTree *tree, int key) {
  clear_scan(tree);
  if (tree->root == NULL) {
    tree->root = av_nodes_create_keys(tree->nodes, &key, 1);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  // Walk down to a leaf, remembering each node passed and the child taken from it.
  NodePath path = {0};
  AvInts slots = {0};
  AvNode *node = tree->root;
  av_nodes_pointer(tree->nodes, "cur", node);
  while (av_node_child_count(node) > 0) {
    int i = child_for(node, key);
    av_push(&path, node);
    av_push(&slots, i);
    node = av_node_child_at(node, i);
    av_nodes_pointer(tree->nodes, "cur", node);
  }
  int i = position(node, key);
  if (i < av_node_key_count(node) && av_node_peek_key(node, i) == key) {
    av_nodes_drop(tree->nodes, "cur");
    return false;
  }
  AvInts keys = keys_of(node);
  av_insert(&keys, i, key);
  av_node_set_keys(node, keys.items, keys.len);
  av_nodes_drop(tree->nodes, "cur");

  // A node with `order` keys has one too many. Splitting it adds a separator to the node above.
  if (av_node_key_count(node) == tree->order) {
    node = split_leaf(tree, node, &path, &slots);
    while (av_node_key_count(node) == tree->order) {
      node = split_internal(tree, node, &path, &slots);
    }
  }
  return true;
}

// Append every key from `low` to `high` inclusive to `found`, in increasing order.
static void range_scan(BPlusTree *tree, int low, int high, AvList *found) {
  clear_scan(tree);
  if (tree->root == NULL) {
    return;
  }
  av_notef(tree->t, "Keys from %d to %d: walk down once, to the leaf where %d would be", low, high, low);
  AvNode *leaf = tree->root;
  av_nodes_pointer(tree->nodes, "cur", leaf);
  while (av_node_child_count(leaf) > 0) {
    leaf = av_node_child_at(leaf, child_for(leaf, low));
    av_nodes_pointer(tree->nodes, "cur", leaf);
  }
  av_notef(tree->t, "Now read along the leaves, following their links, until a key is greater than %d", high);
  bool past = false;
  while (true) {
    int i = 0;
    while (i < av_node_key_count(leaf) && !past) {
      int key = av_node_key(leaf, i);
      if (key > high) {
        past = true;
      } else if (key >= low) {
        av_list_append(found, key);
      }
      i++;
    }
    av_node_mark(leaf, "visited");
    av_push(&tree->scanned, leaf);
    if (past || av_node_next(leaf) == NULL) {
      break;
    }
    leaf = av_node_next(leaf);
    av_nodes_pointer(tree->nodes, "cur", leaf);
  }
  av_nodes_drop(tree->nodes, "cur");
}

static void run(const AvJson *input, AvTracer *t) {
  int order = (int)av_get_int(input, "order");
  BPlusTree tree = {t, order, av_nodes(t, "tree", "tree"), NULL, {0}};
  av_set(t, "order", av_int(order));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int first = (int)av_at_int(operation, 1);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, first);
    } else if (strcmp(name, "contains") == 0) {
      contains(&tree, first);
    } else if (strcmp(name, "range") == 0) {
      int last = (int)av_at_int(operation, 2);
      AvList *found = av_list(t, av_format("keys %d..%d", first, last), NULL);
      range_scan(&tree, first, last, found);
    }
  }
}

ALGOVIZ_TOPIC("trees/b-plus-tree", run);
