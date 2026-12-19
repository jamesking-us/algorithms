// A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.
#include "algoviz/topic.h"

static const char *const LESS = "<";   // to letters that come before this one, in the same position of a word
static const char *const MATCH = "=";  // to the next letter of the words that have this letter here
static const char *const MORE = ">";   // to letters that come after this one, in the same position

typedef AV_VEC(AvNode *) NodeList;
typedef AV_VEC(bool) Bools;

// Stores words: non-empty strings of lowercase letters.
//
// Each node holds one letter (its value is the letter's character code). Along the
// `<` and `>` links the letters of one position form a binary search tree; following
// `=` moves on to the next position. A word is stored if its walk ends at a marked node.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  Bools ends_word;  // does a word end at this node? By node id.
  NodeList marked;  // word ends the last prefix search marked as found
} TernarySearchTree;

static const char *letter_text(char letter) { return av_format("%c", letter); }

static AvNode *create(TernarySearchTree *tree, char letter) {
  av_push(&tree->ends_word, false);
  return av_nodes_create_label(tree->nodes, letter, letter_text(letter));
}

// Found words go back to being plain word ends.
static void clear_marks(TernarySearchTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "done");
  }
  tree->marked.len = 0;
}

static void add_found(TernarySearchTree *tree, AvNode *node, const char *word, AvStrs *found) {
  av_push(found, word);
  av_node_mark(node, "path");
  av_push(&tree->marked, node);
}

// Add a word, creating the nodes its walk is missing. Returns false if it was already there.
static bool insert(TernarySearchTree *tree, const char *word) {
  clear_marks(tree);
  av_notef(tree->t, "Insert \"%s\"", word);
  if (tree->root == NULL) {
    tree->root = create(tree, word[0]);
    av_nodes_pointer(tree->nodes, "root", tree->root);
  }
  AvNode *cur = tree->root;
  const int size = (int)strlen(word);
  int i = 0;
  av_set(tree->t, "letter", av_str(letter_text(word[i])));
  while (true) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    int letter = word[i];
    const char *side = NULL;
    if (letter < here) {
      side = LESS;
    } else if (letter > here) {
      side = MORE;
    } else if (i == size - 1) {
      break;  // the last letter matches: the word ends at this node
    } else {
      side = MATCH;
      ++i;
      av_set(tree->t, "letter", av_str(letter_text(word[i])));
    }
    AvNode *child = av_node_child(cur, side);
    if (child == NULL) {
      child = create(tree, word[i]);
      av_node_set_child(cur, side, child);
    }
    cur = child;
  }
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

// Follow the letters of `text` down from the root. Returns the node of its last letter, or NULL.
static AvNode *walk(TernarySearchTree *tree, const char *text) {
  AvNode *cur = tree->root;
  const int size = (int)strlen(text);
  int i = 0;
  av_set(tree->t, "letter", av_str(letter_text(text[i])));
  while (cur != NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int here = av_node_value(cur);
    int letter = text[i];
    const char *side = NULL;
    if (letter < here) {
      side = LESS;
    } else if (letter > here) {
      side = MORE;
    } else if (i == size - 1) {
      return cur;
    } else {
      side = MATCH;
      ++i;
      av_set(tree->t, "letter", av_str(letter_text(text[i])));
    }
    AvNode *child = av_node_child(cur, side);
    if (child == NULL) {
      av_notef(tree->t, "No \"%s\" link here: nothing stored starts with \"%.*s\"", side, i + 1, text);
    }
    cur = child;
  }
  return NULL;
}

// Is exactly this word stored?
static bool contains(TernarySearchTree *tree, const char *word) {
  clear_marks(tree);
  av_notef(tree->t, "Search for \"%s\"", word);
  AvNode *end = walk(tree, word);
  bool found = end != NULL && tree->ends_word.items[av_node_id(end)];
  if (found) {
    av_notef(tree->t, "A word ends here: \"%s\" is stored", word);
  } else if (end != NULL) {
    av_notef(tree->t, "No word ends here: \"%s\" is only the start of longer words", word);
  }
  if (tree->root != NULL) {
    av_nodes_drop(tree->nodes, "cur");
  }
  return found;
}

// Add every word in this subtree to `found`, in alphabetical order: `<` side, this node, `=` side, `>` side.
static void collect(TernarySearchTree *tree, AvNode *node, const char *prefix, AvStrs *found) {
  if (node == NULL) {
    return;
  }
  collect(tree, av_node_child(node, LESS), prefix, found);
  av_nodes_pointer(tree->nodes, "cur", node);
  const char *word = av_format("%s%c", prefix, (char)av_node_peek(node));
  if (tree->ends_word.items[av_node_id(node)]) {
    add_found(tree, node, word, found);
  }
  collect(tree, av_node_child(node, MATCH), word, found);
  collect(tree, av_node_child(node, MORE), prefix, found);
}

// Every stored word that starts with `prefix`, in alphabetical order.
static AvStrs with_prefix(TernarySearchTree *tree, const char *prefix) {
  clear_marks(tree);
  av_notef(tree->t, "Find the words that start with \"%s\"", prefix);
  AvStrs found = {0};
  AvNode *end = walk(tree, prefix);
  if (end != NULL) {
    av_notef(tree->t, "Every word that starts with \"%s\" ends at this node or below its \"=\" link", prefix);
    if (tree->ends_word.items[av_node_id(end)]) {
      add_found(tree, end, prefix, &found);
    }
    collect(tree, av_node_child(end, MATCH), prefix, &found);
  }
  const char *list = "";
  for (int k = 0; k < found.len; k++) {
    list = av_format("%s%s%s", list, list[0] == '\0' ? "" : ", ", found.items[k]);
  }
  av_set(tree->t, "found", av_str(found.len == 0 ? "none" : list));
  if (tree->root != NULL) {
    av_nodes_drop(tree->nodes, "cur");
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  TernarySearchTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}, {0}};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    const char *word = av_at_str(av_at(operations, k), 1);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, word);
    } else if (strcmp(name, "contains") == 0) {
      contains(&tree, word);
    } else if (strcmp(name, "with_prefix") == 0) {
      with_prefix(&tree, word);
    }
  }
}

ALGOVIZ_TOPIC("trees/ternary-search-tree", run);
