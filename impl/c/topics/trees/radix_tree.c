// A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.
#include "algoviz/topic.h"

static const char ALPHABET[] = "abcdefghijklmnopqrstuvwxyz";
enum { LETTERS = 26 };

typedef AV_VEC(AvNode *) NodeList;
typedef AV_VEC(bool) Bools;
typedef AV_VEC(const char **) LabelTable;

// The `count` letters of `text` from `from` on, as a string of their own.
static const char *sub(const char *text, int from, int count) { return av_format("%.*s", count, text + from); }

// The letters of `text` from `from` to the end.
static const char *from_on(const char *text, int from) { return av_strdup(text + from); }

// How many leading letters two strings share.
static int common_prefix(const char *a, const char *b) {
  int count = 0;
  while (a[count] != '\0' && b[count] != '\0' && a[count] == b[count]) {
    ++count;
  }
  return count;
}

// Stores words: non-empty strings of lowercase letters.
//
// Every link carries one or more letters, and the links out of one node all begin with
// different letters. Apart from the root, a node exists only where a word ends or where
// two or more words part: no node is there just to pass one letter on.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  Bools ends_word;    // does a word end at this node? By node id.
  LabelTable labels;  // by node id: the label of the link that starts with each letter, or ""
  NodeList marked;    // word ends still marked by the last prefix query
  const char *inside;  // set by walk: the label of the link that the text ended inside, or ""
  const char *beyond;  // set by walk: the letters of that link that lie beyond the end of the text
} RadixTree;

// A new node with no links.
static AvNode *create(RadixTree *tree) {
  av_push(&tree->ends_word, false);
  const char **labels = AV_NEW(const char *, LETTERS);
  for (int k = 0; k < LETTERS; k++) labels[k] = "";
  av_push(&tree->labels, labels);
  return av_nodes_create_label(tree->nodes, 0, "·");
}

// The label of the link below `node` that starts with `letter`, or "" if there is none.
static const char *label_for(const RadixTree *tree, const AvNode *node, char letter) {
  return tree->labels.items[av_node_id(node)][letter - 'a'];
}

// Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter.
static void link_nodes(RadixTree *tree, AvNode *above, const char *label, AvNode *below) {
  tree->labels.items[av_node_id(above)][label[0] - 'a'] = label;
  av_node_set_child(above, label, below);
}

// Show how much of the text has been matched: a bar stands between the matched letters and the rest.
static void progress(RadixTree *tree, const char *text, int done) {
  av_set(tree->t, "matched", av_str(av_format("%.*s|%s", done, text, text + done)));
}

// Turn the word ends that the last prefix query marked back into plain word ends.
static void clear_marks(RadixTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "done");
  }
  tree->marked.len = 0;
}

// Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node.
static AvNode *split(RadixTree *tree, AvNode *above, const char *label, int shared, const char *rest) {
  const char *head = sub(label, 0, shared);
  const char *tail = from_on(label, shared);
  if (shared == (int)strlen(rest)) {
    av_notef(tree->t, "\"%s\" ends inside the link \"%s\": split it into \"%s\" and \"%s\" to make a node where the word ends",
             rest, label, head, tail);
  } else {
    av_notef(tree->t, "The link \"%s\" and \"%s\" part after \"%s\": split it into \"%s\" and \"%s\"", label, rest, head,
             head, tail);
  }
  AvNode *below = av_node_child(above, label);
  AvNode *middle = create(tree);
  link_nodes(tree, middle, tail, below);
  av_node_set_child(above, label, NULL);
  link_nodes(tree, above, head, middle);
  return middle;
}

// Add a word. Returns false if it was already there.
static bool insert(RadixTree *tree, const char *word) {
  clear_marks(tree);
  av_notef(tree->t, "Insert \"%s\"", word);
  AvNode *cur = tree->root;
  av_nodes_pointer(tree->nodes, "cur", cur);
  const int size = (int)strlen(word);
  int done = 0;
  while (done < size) {
    progress(tree, word, done);
    const char *rest = from_on(word, done);
    const char *label = label_for(tree, cur, rest[0]);
    if (label[0] == '\0') {
      // Nothing below starts with the next letter: the whole rest becomes one new link.
      AvNode *leaf = create(tree);
      link_nodes(tree, cur, rest, leaf);
      cur = leaf;
      done = size;
    } else {
      int shared = common_prefix(label, rest);
      AvNode *child = av_node_child(cur, label);
      if (shared < (int)strlen(label)) {
        child = split(tree, cur, label, shared, rest);
      }
      cur = child;
      done += shared;
    }
    av_nodes_pointer(tree->nodes, "cur", cur);
  }
  progress(tree, word, done);
  bool added = !tree->ends_word.items[av_node_id(cur)];
  if (added) {
    tree->ends_word.items[av_node_id(cur)] = true;
    av_node_mark(cur, "done");
  } else {
    av_notef(tree->t, "\"%s\" is already stored: nothing changes", word);
  }
  av_nodes_drop(tree->nodes, "cur");
  return added;
}

// Follow `text` down from the root.
//
// Returns the node where it ends. If it ends inside a link, returns the node below that
// link, and leaves the link's label in `inside` and its unused letters in `beyond`.
// Returns NULL if the tree parts from the text.
static AvNode *walk(RadixTree *tree, const char *text) {
  tree->inside = "";
  tree->beyond = "";
  AvNode *cur = tree->root;
  av_nodes_pointer(tree->nodes, "cur", cur);
  const int size = (int)strlen(text);
  int done = 0;
  while (done < size) {
    progress(tree, text, done);
    const char *rest = from_on(text, done);
    const char *label = label_for(tree, cur, rest[0]);
    if (label[0] == '\0') {
      av_notef(tree->t, "No link below this node starts with \"%s\": nothing stored starts with \"%s\"", sub(rest, 0, 1),
               text);
      return NULL;
    }
    int shared = common_prefix(label, rest);
    int label_size = (int)strlen(label);
    if (shared < label_size && shared < (int)strlen(rest)) {
      av_notef(tree->t, "The link \"%s\" and \"%s\" part after \"%s\": nothing stored starts with \"%s\"", label, rest,
               sub(label, 0, shared), text);
      return NULL;
    }
    cur = av_node_child(cur, label);
    if (shared < label_size) {
      tree->inside = label;
      tree->beyond = from_on(label, shared);
      done = size;
    } else {
      done += shared;
      av_nodes_pointer(tree->nodes, "cur", cur);
    }
  }
  progress(tree, text, done);
  return cur;
}

// Is exactly this word stored?
static bool contains(RadixTree *tree, const char *word) {
  clear_marks(tree);
  av_notef(tree->t, "Search for the word \"%s\"", word);
  AvNode *end = walk(tree, word);
  bool found = false;
  if (end != NULL) {
    if (tree->inside[0] != '\0') {
      av_notef(tree->t, "\"%s\" ends inside the link \"%s\", where there is no node: it is not stored", word,
               tree->inside);
    } else if (tree->ends_word.items[av_node_id(end)]) {
      found = true;
      av_notef(tree->t, "A word ends here: \"%s\" is stored", word);
    } else {
      av_notef(tree->t, "No word ends here: \"%s\" is only the start of longer words", word);
    }
  }
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

// Visit the subtree under `node`, whose path spells `text`, and add its words to `found` in order.
static void collect(RadixTree *tree, AvNode *node, const char *text, AvStrs *found) {
  if (tree->ends_word.items[av_node_id(node)]) {
    av_push(found, text);
    av_node_mark(node, "path");
    av_push(&tree->marked, node);
    const char *joined = "";
    for (int i = 0; i < found->len; ++i) {
      joined = av_format("%s%s%s", joined, i > 0 ? ", " : "", found->items[i]);
    }
    av_set(tree->t, "found", av_str(joined));
  }
  for (int k = 0; k < LETTERS; k++) {
    const char *label = label_for(tree, node, ALPHABET[k]);
    if (label[0] != '\0') {
      AvNode *below = av_node_child(node, label);
      av_nodes_pointer(tree->nodes, "cur", below);
      collect(tree, below, av_format("%s%s", text, label), found);
    }
  }
}

// Every stored word that begins with this prefix, in alphabetical order.
static AvStrs starts_with(RadixTree *tree, const char *prefix) {
  clear_marks(tree);
  av_notef(tree->t, "Find the words that start with \"%s\"", prefix);
  av_set(tree->t, "found", av_str("nothing"));
  AvStrs found = {0};
  AvNode *top = walk(tree, prefix);
  if (top != NULL) {
    if (tree->inside[0] != '\0') {
      av_nodes_pointer(tree->nodes, "cur", top);
      av_notef(tree->t, "\"%s\" ended inside the link \"%s\" above this node: every word at or below it starts with \"%s\"",
               prefix, tree->inside, prefix);
    } else {
      av_notef(tree->t, "Every word at or below this node starts with \"%s\"", prefix);
    }
    collect(tree, top, av_format("%s%s", prefix, tree->beyond), &found);
  }
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  RadixTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}, {0}, {0}, "", ""};
  tree.root = create(&tree);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    const char *word = av_at_str(av_at(operations, k), 1);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, word);
    } else if (strcmp(name, "contains") == 0) {
      contains(&tree, word);
    } else if (strcmp(name, "starts_with") == 0) {
      starts_with(&tree, word);
    }
  }
}

ALGOVIZ_TOPIC("trees/radix-tree", run);
