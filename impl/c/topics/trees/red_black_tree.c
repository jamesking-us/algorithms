// A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodePath;
typedef AV_VEC(bool) Bools;

// Keys in a binary search tree that obeys the red-black rules.
//
// 1. Every node is red or black, and the root is black.
// 2. A red node never has a red child.
// 3. Every path from the root down to an empty place passes the same number of black nodes.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  Bools red;  // the colour of each node, by node id
} RedBlackTree;

// An empty place counts as black.
static bool is_red(const RedBlackTree *tree, const AvNode *node) {
  return node != NULL && tree->red.items[av_node_id(node)];
}

static int name(const AvNode *node) { return av_node_peek(node); }

// Lift the left child above `node`. The caller links the returned node in its place.
static AvNode *rotate_right(AvNode *node) {
  AvNode *pivot = av_node_left(node);
  av_node_set_left(node, av_node_right(pivot));  // the keys between the two change sides
  av_node_set_right(pivot, node);
  return pivot;
}

// Lift the right child above `node`. The caller links the returned node in its place.
static AvNode *rotate_left(AvNode *node) {
  AvNode *pivot = av_node_right(node);
  av_node_set_right(node, av_node_left(pivot));  // the keys between the two change sides
  av_node_set_left(pivot, node);
  return pivot;
}

// A new leaf. It is red, which leaves the count of black nodes on every path as it was.
static AvNode *create(RedBlackTree *tree, int key) {
  av_push(&tree->red, true);
  AvNode *node = av_nodes_create(tree->nodes, key);
  av_node_colour(node, "red");
  return node;
}

static void paint(RedBlackTree *tree, AvNode *node, const char *colour) {
  tree->red.items[av_node_id(node)] = strcmp(colour, "red") == 0;
  av_node_colour(node, colour);
}

// `node` is red. While its parent is red too, push the problem up or rotate it away.
static void repair(RedBlackTree *tree, AvNode *node, NodePath *path) {
  AvTracer *t = tree->t;
  while (path->len > 0 && is_red(tree, av_last(path))) {
    AvNode *parent = av_pop(path);
    AvNode *grandparent = av_pop(path);  // exists and is black: a red parent is never the root
    bool on_left = av_node_left(grandparent) == parent;
    AvNode *uncle = on_left ? av_node_right(grandparent) : av_node_left(grandparent);
    if (is_red(tree, uncle)) {
      av_notef(t, "%d and its parent %d are both red, and the uncle %d is red: recolour and move up", name(node),
               name(parent), name(uncle));
      paint(tree, parent, "black");
      paint(tree, uncle, "black");
      paint(tree, grandparent, "red");
      node = grandparent;
      continue;
    }
    AvNode *top = NULL;
    if (on_left) {
      if (av_node_right(parent) == node) {
        av_notef(t, "%d and its parent %d are both red, the uncle is black, and %d is on the inside: rotate left at %d first",
                 name(node), name(parent), name(node), name(parent));
        AvNode *lifted = rotate_left(parent);
        av_node_set_left(grandparent, lifted);
        parent = node;
      }
      av_notef(t, "Rotate right at %d and swap the colours of %d and %d", name(grandparent), name(parent),
               name(grandparent));
      top = rotate_right(grandparent);
    } else {
      if (av_node_left(parent) == node) {
        av_notef(t, "%d and its parent %d are both red, the uncle is black, and %d is on the inside: rotate right at %d first",
                 name(node), name(parent), name(node), name(parent));
        AvNode *lifted = rotate_right(parent);
        av_node_set_right(grandparent, lifted);
        parent = node;
      }
      av_notef(t, "Rotate left at %d and swap the colours of %d and %d", name(grandparent), name(parent),
               name(grandparent));
      top = rotate_left(grandparent);
    }
    // A rotation put another node on top of this subtree: tell whoever points to it.
    if (path->len == 0) {
      tree->root = top;
      av_nodes_pointer(tree->nodes, "root", tree->root);
    } else if (av_node_left(av_last(path)) == grandparent) {
      av_node_set_left(av_last(path), top);
    } else {
      av_node_set_right(av_last(path), top);
    }
    paint(tree, parent, "black");
    paint(tree, grandparent, "red");
    return;
  }
  if (path->len == 0 && is_red(tree, node)) {
    av_notef(t, "%d is the root: colour it black", name(node));
    paint(tree, node, "black");
  }
}

// Add a key and repair the colours. Returns false if it was already there.
static bool insert(RedBlackTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = create(tree, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    paint(tree, tree->root, "black");
    return true;
  }
  // Walk down as in any binary search tree, remembering the path.
  NodePath path = {0};
  AvNode *cur = tree->root;
  AvNode *node = NULL;
  while (true) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
      av_nodes_drop(tree->nodes, "cur");
      return false;
    }
    av_push(&path, cur);
    if (key < here) {
      if (av_node_left(cur) == NULL) {
        node = create(tree, key);
        av_node_set_left(cur, node);
        break;
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_right(cur) == NULL) {
        node = create(tree, key);
        av_node_set_right(cur, node);
        break;
      }
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
  repair(tree, node, &path);
  return true;
}

// Is the key in the tree? The same search as in any binary search tree; colours play no part.
static bool contains(RedBlackTree *tree, int key) {
  AvNode *cur = tree->root;
  bool found = false;
  while (cur != NULL && !found) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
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

static void run(const AvJson *input, AvTracer *t) {
  RedBlackTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}};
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

ALGOVIZ_TOPIC("trees/red-black-tree", run);
