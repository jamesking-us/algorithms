// A binary search tree: smaller keys to the left of every node, larger keys to the right.
#include "algoviz/topic.h"

typedef struct {
  AvNodes *nodes;
  AvNode *root;
} BinarySearchTree;

// Add a key. Returns false if it was already there.
static bool insert(BinarySearchTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = av_nodes_create(tree->nodes, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  AvNode *cur = tree->root;
  while (true) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
      av_nodes_drop(tree->nodes, "cur");
      return false;
    }
    if (key < here) {
      if (av_node_left(cur) == NULL) {
        av_node_set_left(cur, av_nodes_create(tree->nodes, key));
        break;
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_right(cur) == NULL) {
        av_node_set_right(cur, av_nodes_create(tree->nodes, key));
        break;
      }
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
  return true;
}

// Is the key in the tree? Each comparison discards one whole subtree.
static bool contains(BinarySearchTree *tree, int key) {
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

// Remove a key. Returns false if it was not there.
static bool remove_key(BinarySearchTree *tree, int key) {
  AvNode *parent = NULL;
  AvNode *cur = tree->root;
  while (cur != NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
      break;
    }
    parent = cur;
    cur = key < here ? av_node_left(cur) : av_node_right(cur);
  }
  if (cur == NULL) {
    av_nodes_drop(tree->nodes, "cur");
    return false;
  }

  if (av_node_left(cur) != NULL && av_node_right(cur) != NULL) {
    // Two children: copy up the next larger key, then remove the node it came from.
    parent = cur;
    AvNode *successor = av_node_right(cur);
    av_nodes_pointer(tree->nodes, "successor", successor);
    while (av_node_left(successor) != NULL) {
      parent = successor;
      successor = av_node_left(successor);
      av_nodes_pointer(tree->nodes, "successor", successor);
    }
    int moved = av_node_value(successor);
    av_node_set_value(cur, moved);
    cur = successor;
    av_nodes_drop(tree->nodes, "successor");
    av_nodes_pointer(tree->nodes, "cur", cur);
  }

  // Now cur has at most one child, which takes its place.
  AvNode *child = av_node_left(cur) != NULL ? av_node_left(cur) : av_node_right(cur);
  if (parent == NULL) {
    tree->root = child;
    av_nodes_pointer(tree->nodes, "root", tree->root);
  } else if (av_node_left(parent) == cur) {
    av_node_set_left(parent, child);
  } else {
    av_node_set_right(parent, child);
  }
  av_nodes_drop(tree->nodes, "cur");
  av_nodes_free(tree->nodes, cur);
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  BinarySearchTree tree = {av_nodes(t, "tree", "tree"), NULL};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    int key = (int)av_at_int(av_at(operations, k), 1);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, key);
    } else if (strcmp(name, "contains") == 0) {
      contains(&tree, key);
    } else if (strcmp(name, "remove") == 0) {
      remove_key(&tree, key);
    }
  }
}

ALGOVIZ_TOPIC("trees/binary-search-tree", run);
