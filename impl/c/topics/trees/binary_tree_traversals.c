// Binary tree traversals: the four standard orders in which to visit every node of a tree.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeQueue;

typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvList *order;
  AvNode *root;
} BinaryTreeTraversals;

// Build the tree from its level order, with null wherever a child is missing.
static void build(BinaryTreeTraversals *tree, AvTracer *t, const AvJson *values) {
  tree->t = t;
  tree->nodes = av_nodes(t, "tree", "tree");
  tree->order = av_list(t, "order", NULL);
  tree->root = NULL;
  int count = av_len(values);
  if (count == 0 || av_is_null(av_at(values, 0))) {
    return;
  }
  tree->root = av_nodes_create(tree->nodes, (int)av_at_int(values, 0));
  av_nodes_pointer(tree->nodes, "root", tree->root);
  NodeQueue parents = {0};  // nodes whose children have not been read yet
  int head = 0;
  av_push(&parents, tree->root);
  int i = 1;
  while (i < count && head < parents.len) {
    AvNode *parent = parents.items[head++];
    if (!av_is_null(av_at(values, i))) {
      AvNode *child = av_nodes_create(tree->nodes, (int)av_at_int(values, i));
      av_node_set_left(parent, child);
      av_push(&parents, child);
    }
    ++i;
    if (i < count && !av_is_null(av_at(values, i))) {
      AvNode *child = av_nodes_create(tree->nodes, (int)av_at_int(values, i));
      av_node_set_right(parent, child);
      av_push(&parents, child);
    }
    ++i;
  }
}

// Write the node's value to the output.
static void visit(BinaryTreeTraversals *tree, AvNode *node) {
  int value = av_node_value(node);
  av_list_append(tree->order, value);
  av_node_mark(node, "visited");
}

// The node first, then everything to its left, then everything to its right.
static void preorder(BinaryTreeTraversals *tree, AvNode *node) {
  if (node == NULL) {
    return;
  }
  av_enter_with(tree->t, "preorder", {"node", av_int(av_node_peek(node))});
  av_node_mark(node, "active");
  visit(tree, node);
  preorder(tree, av_node_left(node));
  preorder(tree, av_node_right(node));
  av_exit(tree->t);
}

// Everything to the left, then the node, then everything to its right.
static void inorder(BinaryTreeTraversals *tree, AvNode *node) {
  if (node == NULL) {
    return;
  }
  av_enter_with(tree->t, "inorder", {"node", av_int(av_node_peek(node))});
  av_node_mark(node, "active");
  inorder(tree, av_node_left(node));
  visit(tree, node);
  inorder(tree, av_node_right(node));
  av_exit(tree->t);
}

// Everything to the left, then everything to the right, and the node last.
static void postorder(BinaryTreeTraversals *tree, AvNode *node) {
  if (node == NULL) {
    return;
  }
  av_enter_with(tree->t, "postorder", {"node", av_int(av_node_peek(node))});
  av_node_mark(node, "active");
  postorder(tree, av_node_left(node));
  postorder(tree, av_node_right(node));
  visit(tree, node);
  av_exit(tree->t);
}

// Level by level from the top, each level from left to right.
static void levelorder(BinaryTreeTraversals *tree) {
  if (tree->root == NULL) {
    return;
  }
  AvQueue *queue = av_queue(tree->t, "queue", NULL);  // shows the values of the waiting nodes
  NodeQueue waiting = {0};  // the waiting nodes themselves, in the same order
  int head = 0;
  av_push(&waiting, tree->root);
  av_queue_push(queue, av_node_peek(tree->root));
  av_node_mark(tree->root, "frontier");
  while (head < waiting.len) {
    AvNode *node = waiting.items[head++];
    av_queue_pop(queue);
    visit(tree, node);
    AvNode *children[] = {av_node_left(node), av_node_right(node)};
    for (int k = 0; k < 2; k++) {
      AvNode *child = children[k];
      if (child != NULL) {
        av_push(&waiting, child);
        av_queue_push(queue, av_node_peek(child));
        av_node_mark(child, "frontier");
      }
    }
  }
}

// Run one traversal by name.
static void traverse(BinaryTreeTraversals *tree, const char *name) {
  if (strcmp(name, "preorder") == 0) {
    av_note(tree->t, "Pre-order: visit the node, then its left subtree, then its right subtree");
    preorder(tree, tree->root);
  } else if (strcmp(name, "inorder") == 0) {
    av_note(tree->t, "In-order: visit the left subtree, then the node, then its right subtree");
    inorder(tree, tree->root);
  } else if (strcmp(name, "postorder") == 0) {
    av_note(tree->t, "Post-order: visit the left subtree, then the right subtree, then the node");
    postorder(tree, tree->root);
  } else if (strcmp(name, "levelorder") == 0) {
    av_note(tree->t, "Level order: visit the nodes in the order they join the queue");
    levelorder(tree);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  BinaryTreeTraversals tree;
  build(&tree, t, av_get(input, "tree"));
  traverse(&tree, av_get_str(input, "traversal"));
}

ALGOVIZ_TOPIC("trees/binary-tree-traversals", run);
