// A treap: a binary search tree by key that is at the same time a heap by random priority.
#include "algoviz/topic.h"

enum { PRIORITY_BOUND = 100 };  // priorities are drawn below this: small enough to read beside a node

typedef AV_VEC(AvNode *) NodePath;

typedef struct {
  AvNode *node;
  int level;
} NodeLevel;

typedef AV_VEC(NodeLevel) NodeLevels;

// Keys in a binary search tree in which every node also has a random priority.
//
// Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
// to the right. By priority it is a heap: no node has a higher priority than its parent.
// The keys and priorities together fix the shape, whatever order the keys arrive in.
typedef struct {
  AvTracer *t;
  AvPrng *prng;
  AvNodes *nodes;
  AvNode *root;
  AvInts priorities;  // the priority of each node, by node id
} Treap;

static int priority(const Treap *tree, const AvNode *node) { return tree->priorities.items[av_node_id(node)]; }

// Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root.
static void rotate_up(Treap *tree, AvNode *node, AvNode *parent, AvNode *above) {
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

// A new node with the next random priority, shown beside it.
static AvNode *create(Treap *tree, int key) {
  int p = av_prng_next_int(tree->prng, PRIORITY_BOUND);
  av_push(&tree->priorities, p);
  AvNode *node = av_nodes_create(tree->nodes, key);
  av_node_note(node, av_format("p=%d", p));
  return node;
}

// Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there.
static bool insert(Treap *tree, int key) {
  if (tree->root == NULL) {
    tree->root = create(tree, key);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  // Walk down as in any binary search tree, remembering the path.
  NodePath path = {0};
  AvNode *cur = tree->root;
  while (cur != NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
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

  // The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
  while (path.len > 0 && priority(tree, node) > priority(tree, av_last(&path))) {
    AvNode *parent = av_pop(&path);
    const char *side = av_node_left(parent) == node ? "right" : "left";
    av_notef(tree->t, "%d has priority %d, higher than %d of its parent %d: rotate %s at %d", av_node_peek(node),
             priority(tree, node), priority(tree, parent), av_node_peek(parent), side, av_node_peek(parent));
    rotate_up(tree, node, parent, path.len == 0 ? NULL : av_last(&path));
  }
  av_nodes_drop(tree->nodes, "cur");
  return true;
}

// Rotate the key's node down until it is a leaf, then cut it off. False if it was not there.
static bool remove_key(Treap *tree, int key) {
  if (tree->root == NULL) {
    return false;
  }
  AvNode *parent = NULL;
  AvNode *node = tree->root;
  while (node != NULL) {
    av_nodes_pointer(tree->nodes, "cur", node);
    int here = av_node_value(node);
    if (key == here) {
      break;
    }
    parent = node;
    node = key < here ? av_node_left(node) : av_node_right(node);
  }
  if (node == NULL) {
    av_nodes_drop(tree->nodes, "cur");
    return false;
  }

  // Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
  while (av_node_left(node) != NULL || av_node_right(node) != NULL) {
    AvNode *child = NULL;
    if (av_node_right(node) == NULL) {
      child = av_node_left(node);
      av_notef(tree->t, "Remove %d: lift %d, its only child", key, av_node_peek(child));
    } else if (av_node_left(node) == NULL) {
      child = av_node_right(node);
      av_notef(tree->t, "Remove %d: lift %d, its only child", key, av_node_peek(child));
    } else {
      child = priority(tree, av_node_left(node)) >= priority(tree, av_node_right(node)) ? av_node_left(node)
                                                                                         : av_node_right(node);
      av_notef(tree->t, "Remove %d: lift %d, the child with the higher priority (%d on the left, %d on the right)", key,
               av_node_peek(child), priority(tree, av_node_left(node)), priority(tree, av_node_right(node)));
    }
    rotate_up(tree, child, node, parent);
    parent = child;
  }
  if (parent == NULL) {
    tree->root = NULL;
    av_nodes_pointer(tree->nodes, "root", tree->root);
  } else if (av_node_left(parent) == node) {
    av_node_set_left(parent, NULL);
  } else {
    av_node_set_right(parent, NULL);
  }
  av_nodes_drop(tree->nodes, "cur");
  av_nodes_free(tree->nodes, node);
  return true;
}

// Is the key in the tree? The same search as in any binary search tree.
static bool contains(Treap *tree, int key) {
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

// The number of levels in the tree, untraced.
static int height(const Treap *tree) {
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
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Treap tree = {t, &prng, av_nodes(t, "tree", "tree"), NULL, {0}};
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

ALGOVIZ_TOPIC("trees/treap", run);
