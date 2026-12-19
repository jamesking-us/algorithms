// An AVL tree: a binary search tree that rotates after every insert to stay balanced.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodePath;

typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  AvInts heights;  // levels in the subtree under each node, by node id
} AvlTree;

// The number of levels in the subtree under `node`; 0 for an empty subtree.
static int height(const AvlTree *tree, const AvNode *node) {
  return node == NULL ? 0 : tree->heights.items[av_node_id(node)];
}

static void update_height(AvlTree *tree, AvNode *node) {
  int left = height(tree, av_node_left(node));
  int right = height(tree, av_node_right(node));
  int updated = 1 + (left > right ? left : right);
  if (updated != tree->heights.items[av_node_id(node)]) {
    tree->heights.items[av_node_id(node)] = updated;
    av_node_note(node, av_format("h=%d", updated));
  }
}

// A new leaf. Its subtree is one level tall.
static AvNode *create(AvlTree *tree, int key) {
  av_push(&tree->heights, 1);
  AvNode *node = av_nodes_create(tree->nodes, key);
  av_node_note(node, "h=1");
  return node;
}

// Lift the left child above `node`. The caller links the returned node in its place.
static AvNode *rotate_right(AvlTree *tree, AvNode *node) {
  AvNode *pivot = av_node_left(node);
  av_node_set_left(node, av_node_right(pivot));  // the keys between the two change sides
  av_node_set_right(pivot, node);
  update_height(tree, node);
  update_height(tree, pivot);
  return pivot;
}

// Lift the right child above `node`. The caller links the returned node in its place.
static AvNode *rotate_left(AvlTree *tree, AvNode *node) {
  AvNode *pivot = av_node_right(node);
  av_node_set_right(node, av_node_left(pivot));  // the keys between the two change sides
  av_node_set_left(pivot, node);
  update_height(tree, node);
  update_height(tree, pivot);
  return pivot;
}

// Rotate if one side of `node` is two levels taller. Returns the top of the subtree.
static AvNode *rebalance(AvlTree *tree, AvNode *node) {
  update_height(tree, node);
  int balance = height(tree, av_node_left(node)) - height(tree, av_node_right(node));
  if (balance > 1) {
    av_node_mark(node, "active");
    AvNode *child = av_node_left(node);
    if (height(tree, av_node_left(child)) >= height(tree, av_node_right(child))) {
      av_notef(tree->t, "Left-left case: rotate right at %d", av_node_peek(node));
    } else {
      av_notef(tree->t, "Left-right case: rotate left at %d, then right at %d", av_node_peek(child),
               av_node_peek(node));
      child = rotate_left(tree, child);
      av_node_set_left(node, child);
    }
    return rotate_right(tree, node);
  }
  if (balance < -1) {
    av_node_mark(node, "active");
    AvNode *child = av_node_right(node);
    if (height(tree, av_node_right(child)) >= height(tree, av_node_left(child))) {
      av_notef(tree->t, "Right-right case: rotate left at %d", av_node_peek(node));
    } else {
      av_notef(tree->t, "Right-left case: rotate right at %d, then left at %d", av_node_peek(child),
               av_node_peek(node));
      child = rotate_right(tree, child);
      av_node_set_right(node, child);
    }
    return rotate_left(tree, node);
  }
  return node;
}

// Add a key and restore the balance. Returns false if it was already there.
static bool insert(AvlTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = create(tree, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  // Walk down as in any binary search tree, remembering the path.
  NodePath path = {0};
  AvNode *cur = tree->root;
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
        av_node_set_left(cur, create(tree, key));
        break;
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_right(cur) == NULL) {
        av_node_set_right(cur, create(tree, key));
        break;
      }
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(tree->nodes, "cur");

  // Walk back up the path: only these nodes have a subtree that grew.
  while (path.len > 0) {
    AvNode *node = av_pop(&path);
    AvNode *top = rebalance(tree, node);
    if (top != node) {
      // A rotation put another node on top of this subtree: tell whoever points to it.
      if (path.len == 0) {
        tree->root = top;
        av_nodes_pointer(tree->nodes, "root", tree->root);
      } else if (av_node_left(av_last(&path)) == node) {
        av_node_set_left(av_last(&path), top);
      } else {
        av_node_set_right(av_last(&path), top);
      }
      av_node_mark(node, "idle");
    }
  }
  return true;
}

// Is the key in the tree? The same search as in any binary search tree.
static bool contains(AvlTree *tree, int key) {
  if (tree->root == NULL) {
    return false;
  }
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
  AvlTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}};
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

ALGOVIZ_TOPIC("trees/avl-tree", run);
