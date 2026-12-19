// A splay tree: a binary search tree that rotates every key it touches up to the root.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodePath;

typedef struct {
  AvNode *node;
  int level;
} NodeLevel;

typedef AV_VEC(NodeLevel) NodeLevels;

// Keys in a binary search tree with no balance information at all.
//
// Every operation ends by splaying: the node it reached is rotated to the root, two levels
// at a time. Keys used recently are therefore near the top, and a long path gets about
// half as long each time it is walked.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
} SplayTree;

// Walk down towards the key. The path ends at its node, or at the last node before the walk fell off.
static NodePath descend(SplayTree *tree, int key) {
  NodePath path = {0};
  AvNode *cur = tree->root;
  while (cur != NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    av_push(&path, cur);
    int here = av_node_value(cur);
    if (key == here) {
      break;
    }
    cur = key < here ? av_node_left(cur) : av_node_right(cur);
  }
  av_set(tree->t, "depth", av_int(path.len - 1));
  return path;
}

// Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root.
static void rotate_up(SplayTree *tree, AvNode *node, AvNode *parent, AvNode *above) {
  if (av_node_left(parent) == node) {
    av_node_set_left(parent, av_node_right(node));  // the keys between the two change sides
    av_node_set_right(node, parent);
  } else {
    av_node_set_right(parent, av_node_left(node));  // the keys between the two change sides
    av_node_set_left(node, parent);
  }
  if (above == NULL) {
    tree->root = node;
    av_nodes_pointer(tree->nodes, "root", tree->root);
  } else if (av_node_left(above) == parent) {
    av_node_set_left(above, node);
  } else {
    av_node_set_right(above, node);
  }
}

// Rotate the last node of the path up until only the first `keep` nodes of the path are above it.
static void splay(SplayTree *tree, NodePath *path, int keep) {
  AvNode *node = av_pop(path);
  while (path->len > keep) {
    AvNode *parent = av_pop(path);
    if (path->len == keep) {
      const char *side = av_node_left(parent) == node ? "right" : "left";
      av_notef(tree->t, "Zig: %d is one level below the top: a single rotation, %s at %d", av_node_peek(node), side,
               av_node_peek(parent));
      rotate_up(tree, node, parent, path->len == 0 ? NULL : av_last(path));
      break;
    }
    AvNode *grand = av_pop(path);
    AvNode *above = path->len == 0 ? NULL : av_last(path);
    bool node_is_left = av_node_left(parent) == node;
    bool parent_is_left = av_node_left(grand) == parent;
    if (node_is_left == parent_is_left) {
      const char *side = node_is_left ? "right" : "left";
      av_notef(tree->t, "Zig-zig: %d and its parent %d are both %s children: rotate %s at %d, then %s at %d",
               av_node_peek(node), av_node_peek(parent), node_is_left ? "left" : "right", side, av_node_peek(grand),
               side, av_node_peek(parent));
      rotate_up(tree, parent, grand, above);
      rotate_up(tree, node, parent, above);
    } else {
      const char *first = node_is_left ? "right" : "left";
      const char *second = node_is_left ? "left" : "right";
      av_notef(tree->t, "Zig-zag: %d is a %s child and its parent %d a %s child: rotate %s at %d, then %s at %d",
               av_node_peek(node), node_is_left ? "left" : "right", av_node_peek(parent),
               parent_is_left ? "left" : "right", first, av_node_peek(parent), second, av_node_peek(grand));
      rotate_up(tree, node, parent, grand);
      rotate_up(tree, node, grand, above);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
}

// Is the key in the tree? Either way, the last node on the walk becomes the root.
static bool contains(SplayTree *tree, int key) {
  if (tree->root == NULL) {
    return false;
  }
  NodePath path = descend(tree, key);
  bool found = av_node_peek(av_last(&path)) == key;
  if (!found) {
    av_notef(tree->t, "%d is not in the tree: splay the last node on the way, %d", key, av_node_peek(av_last(&path)));
  }
  splay(tree, &path, 0);
  return found;
}

// Add a key as a leaf and splay it to the root. Returns false if it was already there.
static bool insert(SplayTree *tree, int key) {
  if (tree->root == NULL) {
    tree->root = av_nodes_create(tree->nodes, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  NodePath path = descend(tree, key);
  AvNode *last = av_last(&path);
  bool added = av_node_peek(last) != key;
  if (added) {
    AvNode *node = av_nodes_create(tree->nodes, key);
    if (key < av_node_peek(last)) {
      av_node_set_left(last, node);
    } else {
      av_node_set_right(last, node);
    }
    av_push(&path, node);
    av_nodes_pointer(tree->nodes, "cur", node);
  }
  splay(tree, &path, 0);
  return added;
}

// Splay the key to the root, cut the root out and join its two subtrees. False if it was not there.
static bool remove_key(SplayTree *tree, int key) {
  if (tree->root == NULL) {
    return false;
  }
  NodePath path = descend(tree, key);
  bool found = av_node_peek(av_last(&path)) == key;
  if (!found) {
    av_notef(tree->t, "%d is not in the tree: splay the last node on the way, %d", key, av_node_peek(av_last(&path)));
  }
  splay(tree, &path, 0);
  if (!found) {
    return false;
  }
  AvNode *old = tree->root;
  if (av_node_left(old) == NULL) {
    av_notef(tree->t, "Remove the root %d: nothing is smaller, so its right subtree is the whole tree", key);
    tree->root = av_node_right(old);
  } else {
    av_notef(tree->t,
             "Remove the root %d: splay the largest smaller key to the top of the left subtree, then hang the right subtree from it",
             key);
    path.len = 0;
    av_push(&path, old);
    AvNode *cur = av_node_left(old);
    while (cur != NULL) {
      av_nodes_pointer(tree->nodes, "cur", cur);
      av_push(&path, cur);
      cur = av_node_right(cur);
    }
    splay(tree, &path, 1);
    AvNode *top = av_node_left(old);  // the largest key on the left: it has no right child
    if (av_node_right(old) != NULL) {
      av_node_set_right(top, av_node_right(old));
    }
    tree->root = top;
  }
  av_nodes_pointer(tree->nodes, "root", tree->root);
  av_nodes_free(tree->nodes, old);
  return true;
}

// The number of levels in the tree, untraced.
static int height(const SplayTree *tree) {
  int tallest = 0;
  NodeLevels stack = {0};
  if (tree->root != NULL) {
    av_push(&stack, (NodeLevel){tree->root, 1});
  }
  while (stack.len > 0) {
    NodeLevel top = av_pop(&stack);
    if (top.level > tallest) tallest = top.level;
    AvNode *children[] = {av_node_left(top.node), av_node_right(top.node)};
    for (int k = 0; k < 2; k++) {
      if (children[k] != NULL) {
        av_push(&stack, (NodeLevel){children[k], top.level + 1});
      }
    }
  }
  return tallest;
}

static void run(const AvJson *input, AvTracer *t) {
  SplayTree tree = {t, av_nodes(t, "tree", "tree"), NULL};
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
    av_set(t, "height", av_int(height(&tree)));
  }
}

ALGOVIZ_TOPIC("trees/splay-tree", run);
