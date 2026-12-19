// An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.
#include "algoviz/topic.h"

typedef AV_VEC(bool) Bools;

// Keys in a binary search tree that obeys Andersson's level rules.
//
// 1. A leaf has level 1.
// 2. A left child has a level one less than its parent's.
// 3. A right child has the same level as its parent or one less; a right grandchild has a
//    smaller level than its grandparent.
// 4. A node above level 1 has two children.
//
// A right child on its parent's level is a horizontal link: the two nodes together are a
// 3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which
// only right children may be red.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  AvInts level;  // the level of each node, by node id
  Bools red;     // how each node is painted, by node id
} AATree;

// An empty place is level 0.
static int level_of(const AATree *tree, const AvNode *node) {
  return node == NULL ? 0 : tree->level.items[av_node_id(node)];
}

// A left child on its parent's level is a horizontal link pointing the wrong way: rotate right.
static AvNode *skew(AATree *tree, AvNode *node) {
  AvNode *left = av_node_left(node);
  if (left == NULL || level_of(tree, left) != level_of(tree, node)) {
    return node;
  }
  av_notef(tree->t, "Skew: %d is a left child on the level of %d: rotate right", av_node_peek(left), av_node_peek(node));
  av_node_set_left(node, av_node_right(left));
  av_node_set_right(left, node);
  return left;
}

// Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level.
static AvNode *split(AATree *tree, AvNode *node) {
  AvNode *right = av_node_right(node);
  if (right == NULL || level_of(tree, av_node_right(right)) != level_of(tree, node)) {
    return node;
  }
  av_notef(tree->t, "Split: %d, %d and %d are on one level: rotate left and lift %d", av_node_peek(node),
           av_node_peek(right), av_node_peek(av_node_right(right)), av_node_peek(right));
  av_node_set_right(node, av_node_left(right));
  av_node_set_left(right, node);
  int *level = &tree->level.items[av_node_id(right)];
  (*level)++;
  av_node_note(right, av_format("L%d", *level));
  return right;
}

// A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red.
static AvNode *create(AATree *tree, int key) {
  AvNode *node = av_nodes_create(tree->nodes, key);
  av_push(&tree->level, 1);
  av_push(&tree->red, true);
  av_node_note(node, "L1");
  av_node_colour(node, "red");
  return node;
}

// Insert into the subtree under `node`, and return the node now at the top of that subtree.
static AvNode *insert_at(AATree *tree, AvNode *node, int key) {
  if (node == NULL) {
    return create(tree, key);
  }
  av_nodes_pointer(tree->nodes, "cur", node);
  const int here = av_node_value(node);
  if (key == here) {
    return node;
  }
  if (key < here) {
    AvNode *child = insert_at(tree, av_node_left(node), key);
    if (child != av_node_left(node)) av_node_set_left(node, child);
  } else {
    AvNode *child = insert_at(tree, av_node_right(node), key);
    if (child != av_node_right(node)) av_node_set_right(node, child);
  }
  av_nodes_pointer(tree->nodes, "cur", node);
  node = skew(tree, node);
  node = split(tree, node);
  return node;
}

// Paint red each node on the level of its parent, and black every other, where that has changed.
static void paint(AATree *tree, AvNode *node, int above) {
  if (node == NULL) return;
  const int id = av_node_id(node);
  const bool red = tree->level.items[id] == above;
  if (red != tree->red.items[id]) {
    tree->red.items[id] = red;
    av_node_colour(node, red ? "red" : "black");
  }
  paint(tree, av_node_left(node), tree->level.items[id]);
  paint(tree, av_node_right(node), tree->level.items[id]);
}

// Add a key as a new leaf, then skew and split every node on the way back up. False if it was there.
static bool insert(AATree *tree, int key) {
  const int count = tree->level.len;
  AvNode *top = insert_at(tree, tree->root, key);
  av_nodes_drop(tree->nodes, "cur");
  if (top != tree->root) {
    tree->root = top;
    av_nodes_pointer(tree->nodes, "root", tree->root);
  }
  paint(tree, tree->root, 0);
  return tree->level.len > count;
}

// Is the key in the tree? The search of any binary search tree; levels play no part.
static bool contains(AATree *tree, int key) {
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

static void run(const AvJson *input, AvTracer *t) {
  AATree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}, {0}};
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

ALGOVIZ_TOPIC("trees/aa-tree", run);
