// A trie: a tree of letters in which the path from the root to a node spells a prefix.
#include "algoviz/topic.h"

typedef AV_VEC(bool) Bools;

// Stores words: non-empty strings of lowercase letters.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  Bools ends_word;  // does a word end at this node? By node id.
} Trie;

static Trie trie_new(AvTracer *t) {
  Trie trie = {t, av_nodes(t, "trie", "tree"), NULL, {0}};
  trie.root = av_nodes_create_label(trie.nodes, 0, "·");
  av_push(&trie.ends_word, false);
  return trie;
}

// Add a word. Returns false if it was already there.
static bool insert(Trie *trie, const char *word) {
  av_notef(trie->t, "Insert \"%s\"", word);
  AvNode *cur = trie->root;
  av_nodes_pointer(trie->nodes, "cur", cur);
  for (const char *ch = word; *ch != '\0'; ch++) {
    const char *letter = av_format("%c", *ch);
    AvNode *child = av_node_child(cur, letter);
    if (child == NULL) {
      child = av_nodes_create_label(trie->nodes, 0, letter);
      av_push(&trie->ends_word, false);
      av_node_set_child(cur, letter, child);
    }
    cur = child;
    av_nodes_pointer(trie->nodes, "cur", cur);
  }
  bool added = !trie->ends_word.items[av_node_id(cur)];
  if (added) {
    trie->ends_word.items[av_node_id(cur)] = true;
    av_node_mark(cur, "done");
  } else {
    av_notef(trie->t, "\"%s\" is already stored: nothing changes", word);
  }
  av_nodes_drop(trie->nodes, "cur");
  return added;
}

// Follow the letters of `text` down from the root. Returns the node reached, or NULL.
static AvNode *walk(Trie *trie, const char *text) {
  AvNode *cur = trie->root;
  av_nodes_pointer(trie->nodes, "cur", cur);
  for (const char *ch = text; *ch != '\0'; ch++) {
    const char *letter = av_format("%c", *ch);
    AvNode *child = av_node_child(cur, letter);
    if (child == NULL) {
      av_notef(trie->t, "No \"%s\" below this node: nothing stored starts with \"%s\"", letter, text);
      return NULL;
    }
    cur = child;
    av_nodes_pointer(trie->nodes, "cur", cur);
  }
  return cur;
}

// Is exactly this word stored?
static bool contains(Trie *trie, const char *word) {
  av_notef(trie->t, "Search for the word \"%s\"", word);
  AvNode *end = walk(trie, word);
  bool found = end != NULL && trie->ends_word.items[av_node_id(end)];
  if (found) {
    av_notef(trie->t, "A word ends here: \"%s\" is stored", word);
  } else if (end != NULL) {
    av_notef(trie->t, "No word ends here: \"%s\" is only the start of longer words", word);
  }
  av_nodes_drop(trie->nodes, "cur");
  return found;
}

// Does any stored word begin with this prefix?
static bool starts_with(Trie *trie, const char *prefix) {
  av_notef(trie->t, "Search for the prefix \"%s\"", prefix);
  AvNode *end = walk(trie, prefix);
  if (end != NULL) {
    av_notef(trie->t, "Every letter was matched: at least one word starts with \"%s\"", prefix);
  }
  av_nodes_drop(trie->nodes, "cur");
  return end != NULL;
}

static void run(const AvJson *input, AvTracer *t) {
  Trie trie = trie_new(t);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    const char *word = av_at_str(av_at(operations, k), 1);
    if (strcmp(name, "insert") == 0) {
      insert(&trie, word);
    } else if (strcmp(name, "contains") == 0) {
      contains(&trie, word);
    } else if (strcmp(name, "starts_with") == 0) {
      starts_with(&trie, word);
    }
  }
}

ALGOVIZ_TOPIC("trees/trie", run);
