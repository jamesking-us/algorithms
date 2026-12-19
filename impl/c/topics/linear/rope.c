// A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
// cutting one in two, inserting and deleting move a few links instead of copying the text.
#include "algoviz/topic.h"

// A string as a tree. A leaf holds a piece of the text; its value is the piece's length.
//
// Every other node has two children, and its value is its weight: the number of characters
// under its left child. The tree is not rebalanced.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvStrs text;  // text.items[id] is the piece held by leaf number id
  AvNode *root;
} Rope;

// Two trees: the part before a cut and the part after it.
typedef struct {
  AvNode *first;
  AvNode *second;
} Halves;

// A new leaf holding a piece of text.
static AvNode *make_leaf(Rope *rope, const char *piece) {
  AvNode *node = av_nodes_create_label(rope->nodes, (int)strlen(piece), piece);
  while (rope->text.len <= av_node_id(node)) {
    av_push(&rope->text, NULL);
  }
  rope->text.items[av_node_id(node)] = av_strdup(piece);
  return node;
}

// How many characters are under a node: its own value plus those of the nodes down its right side.
static int length(AvNode *node) {
  int total = 0;
  while (node != NULL) {
    total += av_node_value(node);  // a weight counts the left subtree, so only the right one is still to add
    node = av_node_right(node);
  }
  return total;
}

// A balanced tree over pieces[lo, hi), or NULL if there are none.
static AvNode *build(Rope *rope, const char *const *pieces, int lo, int hi) {
  if (lo == hi) {
    return NULL;
  }
  if (hi - lo == 1) {
    return make_leaf(rope, pieces[lo]);
  }
  int mid = (lo + hi) / 2;
  AvNode *left = build(rope, pieces, lo, mid);
  AvNode *right = build(rope, pieces, mid, hi);
  int weight = length(left);
  AvNode *node = av_nodes_create(rope->nodes, weight);
  av_node_set_left(node, left);
  av_node_set_right(node, right);
  return node;
}

static Rope rope_new(AvTracer *t, const char *const *pieces, int n) {
  Rope rope = {t, av_nodes(t, "rope", "tree"), {0}, NULL};
  rope.root = build(&rope, pieces, 0, n);
  av_nodes_pointer(rope.nodes, "root", rope.root);
  return rope;
}

// Concatenate: one new root above this rope and the tree `other`. No text is copied.
static void join(Rope *rope, AvNode *other) {
  if (other == NULL) {
    return;
  }
  if (rope->root == NULL) {
    rope->root = other;
    av_nodes_pointer(rope->nodes, "root", rope->root);
    return;
  }
  int weight = length(rope->root);
  AvNode *node = av_nodes_create(rope->nodes, weight);
  av_nodes_pointer(rope->nodes, "root", node);
  av_node_set_left(node, rope->root);
  av_node_set_right(node, other);
  rope->root = node;
}

// Cut the tree under `node` after its first i characters: (the part before, the part after).
static Halves split_under(Rope *rope, AvNode *node, int i) {
  if (node == NULL || i == 0) {
    return (Halves){NULL, node};
  }
  if (av_node_left(node) == NULL) {
    const char *piece = rope->text.items[av_node_id(node)];
    if (i == (int)strlen(piece)) {
      return (Halves){node, NULL};
    }
    // The cut falls inside this piece: two shorter leaves replace it.
    AvNode *first = make_leaf(rope, av_format("%.*s", i, piece));
    AvNode *second = make_leaf(rope, piece + i);
    av_nodes_free(rope->nodes, node);
    return (Halves){first, second};
  }
  int weight = av_node_value(node);
  if (i < weight) {
    // The cut is in the left subtree: this node keeps what is after the cut.
    Halves halves = split_under(rope, av_node_left(node), i);
    if (av_node_left(node) != halves.second) {
      av_node_set_left(node, halves.second);
    }
    av_node_set_value(node, weight - i);
    return (Halves){halves.first, node};
  }
  if (i == weight) {
    // The cut falls exactly between the two subtrees: this node is not needed any more.
    AvNode *first = av_node_left(node);
    AvNode *second = av_node_right(node);
    av_nodes_free(rope->nodes, node);
    return (Halves){first, second};
  }
  // The cut is in the right subtree: this node keeps what is before the cut.
  Halves halves = split_under(rope, av_node_right(node), i - weight);
  if (halves.second != NULL && av_node_right(node) != halves.first) {
    av_node_set_right(node, halves.first);
  }
  return (Halves){node, halves.second};
}

// Split, without showing where the second tree is.
static AvNode *cut(Rope *rope, int i) {
  Halves halves = split_under(rope, rope->root, i);
  if (halves.first != rope->root) {
    rope->root = halves.first;
    av_nodes_pointer(rope->nodes, "root", rope->root);
  }
  return halves.second;
}

// Free every node of a tree that has been cut off.
static void release(Rope *rope, AvNode *node) {
  if (node == NULL) {
    return;
  }
  release(rope, av_node_left(node));
  release(rope, av_node_right(node));
  av_nodes_free(rope->nodes, node);
}

// The character at position i, counting from 0. The position must exist.
static char index_of(Rope *rope, int i) {
  AvNode *node = rope->root;
  av_set(rope->t, "i", av_int(i));
  av_nodes_pointer(rope->nodes, "cur", node);
  while (av_node_left(node) != NULL) {
    int weight = av_node_value(node);
    if (i < weight) {
      node = av_node_left(node);
    } else {
      i -= weight;  // skip the whole left subtree
      av_set(rope->t, "i", av_int(i));
      node = av_node_right(node);
    }
    av_nodes_pointer(rope->nodes, "cur", node);
  }
  char letter = rope->text.items[av_node_id(node)][i];
  av_nodes_drop(rope->nodes, "cur");
  return letter;
}

// Join a second rope, built from `pieces`, to the end of this one.
static void concat(Rope *rope, const char *const *pieces, int n) {
  AvNode *other = build(rope, pieces, 0, n);
  if (other != NULL) {
    av_nodes_pointer(rope->nodes, "tail", other);
    join(rope, other);
    av_nodes_drop(rope->nodes, "tail");
  }
}

// Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own.
static AvNode *split(Rope *rope, int i) {
  AvNode *tail = cut(rope, i);
  if (tail != NULL) {
    av_nodes_pointer(rope->nodes, "tail", tail);
  }
  return tail;
}

// Throw away a tree that `split` returned.
static void discard(Rope *rope, AvNode *tail) {
  if (tail != NULL) {
    av_nodes_drop(rope->nodes, "tail");
    release(rope, tail);
  }
}

// Put a piece of text, not empty, in before position i: one split and two concatenations.
static void insert(Rope *rope, int i, const char *piece) {
  AvNode *tail = split(rope, i);
  AvNode *leaf = make_leaf(rope, piece);
  join(rope, leaf);
  if (tail != NULL) {
    join(rope, tail);
    av_nodes_drop(rope->nodes, "tail");
  }
}

// Remove the characters from position i up to but not including j: two splits and one concatenation.
static void remove_range(Rope *rope, int i, int j) {
  AvNode *tail = split(rope, j);
  AvNode *middle = cut(rope, i);
  release(rope, middle);
  if (tail != NULL) {
    join(rope, tail);
    av_nodes_drop(rope->nodes, "tail");
  }
}

// The text under a node, read off its leaves from left to right. Untraced.
static const char *string_under(const Rope *rope, AvNode *node) {
  if (node == NULL) {
    return "";
  }
  if (av_node_left(node) == NULL) {
    return rope->text.items[av_node_id(node)];
  }
  return av_format("%s%s", string_under(rope, av_node_left(node)), string_under(rope, av_node_right(node)));
}

// The whole text. Untraced.
static const char *to_string(const Rope *rope) { return string_under(rope, rope->root); }

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *pieces = av_get(input, "pieces");
  Rope rope = rope_new(t, av_as_strs(pieces), av_len(pieces));
  av_set(t, "text", av_str(to_string(&rope)));
  AvNode *cut_off = NULL;  // what the last split cut off: shown until the next operation
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    discard(&rope, cut_off);
    cut_off = NULL;
    if (strcmp(name, "index") == 0) {
      int i = (int)av_at_int(operation, 1);
      char letter = index_of(&rope, i);
      av_notef(t, "Character %d is \"%c\"", i, letter);
    } else if (strcmp(name, "concat") == 0) {
      const AvJson *more = av_at(operation, 1);
      concat(&rope, av_as_strs(more), av_len(more));
      av_set(t, "text", av_str(to_string(&rope)));
    } else if (strcmp(name, "split") == 0) {
      int i = (int)av_at_int(operation, 1);
      cut_off = split(&rope, i);
      av_set(t, "text", av_str(to_string(&rope)));
      av_notef(t, "Split after %d characters: \"%s\" and \"%s\"", i, to_string(&rope), string_under(&rope, cut_off));
    } else if (strcmp(name, "insert") == 0) {
      int i = (int)av_at_int(operation, 1);
      const char *piece = av_at_str(operation, 2);
      av_notef(t, "Insert \"%s\" before character %d: split there, then join on the piece and the rest", piece, i);
      insert(&rope, i, piece);
      av_set(t, "text", av_str(to_string(&rope)));
    } else if (strcmp(name, "delete") == 0) {
      int i = (int)av_at_int(operation, 1);
      int j = (int)av_at_int(operation, 2);
      av_notef(t, "Delete characters %d up to %d: split at both ends, then join the outer parts", i, j);
      remove_range(&rope, i, j);
      av_set(t, "text", av_str(to_string(&rope)));
    }
  }
}

ALGOVIZ_TOPIC("linear/rope", run);
