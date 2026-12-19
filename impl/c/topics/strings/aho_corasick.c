// Aho-Corasick: find every occurrence of several patterns in one pass over a text.
#include "algoviz/topic.h"

static const char *const kAlphabet = "abcdefghijklmnopqrstuvwxyz";

typedef AV_VEC(AvNode *) NodeVec;

// A trie of the patterns with a failure link at every node.
//
// The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
// string spelled on the way down to it, and its failure link leads to the node for the
// longest proper suffix of that string that is also in the trie.
typedef struct {
  AvTracer *t;
  const char **patterns;
  int pattern_count;
  AvNodes *nodes;
  AvNode *root;
  // Four facts about every node, by node id.
  AvStrs spelled;  // the letters from the root to the node
  AvInts ends;     // the pattern that ends at the node, or -1
  NodeVec fail;    // where to carry on when no child fits
  NodeVec output;  // the nearest node along the failure links where a pattern ends
} Automaton;

static AvNode *create(Automaton *a, const char *label, const char *spelled) {
  AvNode *node = av_nodes_create_label(a->nodes, 0, label);
  av_push(&a->spelled, spelled);
  av_push(&a->ends, -1);
  av_push(&a->fail, NULL);
  av_push(&a->output, NULL);
  return node;
}

// Add one pattern to the trie, as in any trie.
static void insert(Automaton *a, int index, const char *pattern) {
  av_notef(a->t, "Insert \"%s\"", pattern);
  AvNode *cur = a->root;
  av_nodes_pointer(a->nodes, "cur", cur);
  for (const char *p = pattern; *p != '\0'; p++) {
    const char *letter = av_format("%c", *p);
    AvNode *child = av_node_child(cur, letter);
    if (child == NULL) {
      child = create(a, letter, av_format("%s%s", a->spelled.items[av_node_id(cur)], letter));
      av_node_set_child(cur, letter, child);
    }
    cur = child;
    av_nodes_pointer(a->nodes, "cur", cur);
  }
  a->ends.items[av_node_id(cur)] = index;
  av_node_mark(cur, "done");
}

// The node for the longest suffix of node's string plus `letter` that is in the trie.
//
// Follows the child for the letter if there is one; otherwise falls back along failure
// links until there is one, or until the root. The pointer named `tag` shows the walk.
static AvNode *step(Automaton *a, AvNode *node, const char *letter, const char *tag) {
  while (node != a->root && av_node_child(node, letter) == NULL) {
    node = a->fail.items[av_node_id(node)];
    av_nodes_pointer(a->nodes, tag, node);
  }
  AvNode *child = av_node_child(node, letter);
  if (child != NULL) {
    node = child;
    av_nodes_pointer(a->nodes, tag, node);
  }
  return node;
}

// Give every node its failure link, level by level, so that shorter strings come first.
static void link_failures(Automaton *a) {
  av_note(a->t, "Failure links, level by level. A node with no note falls back to the root");
  NodeVec queue = {0};
  av_push(&queue, a->root);
  for (int head = 0; head < queue.len; head++) {
    AvNode *node = queue.items[head];
    for (const char *ch = kAlphabet; *ch != '\0'; ch++) {
      const char *letter = av_format("%c", *ch);
      AvNode *child = av_node_child(node, letter);
      if (child == NULL) continue;
      av_nodes_pointer(a->nodes, "cur", child);
      AvNode *target;
      if (node == a->root) {
        target = a->root;  // one letter has no proper suffix but the empty string
        av_nodes_pointer(a->nodes, "fall", target);
      } else {
        // The child's string is the parent's plus a letter, so its suffixes are the
        // parent's suffixes plus that letter: start from the parent's failure link.
        av_nodes_pointer(a->nodes, "fall", a->fail.items[av_node_id(node)]);
        target = step(a, a->fail.items[av_node_id(node)], letter, "fall");
      }
      a->fail.items[av_node_id(child)] = target;
      if (target != a->root) {
        av_node_note(child, av_format("→%s", a->spelled.items[av_node_id(target)]));
      }
      a->output.items[av_node_id(child)] =
          a->ends.items[av_node_id(target)] >= 0 ? target : a->output.items[av_node_id(target)];
      av_push(&queue, child);
    }
  }
  av_nodes_drop(a->nodes, "fall");
  av_nodes_drop(a->nodes, "cur");
}

static void build(Automaton *a, const char **patterns, int count, AvTracer *t) {
  *a = (Automaton){.t = t, .patterns = patterns, .pattern_count = count};
  a->nodes = av_nodes(t, "trie", "tree");
  a->root = create(a, "·", "");
  for (int index = 0; index < count; index++) {
    insert(a, index, patterns[index]);
  }
  link_failures(a);
}

// Every occurrence in the text, in the order found; returns how many there are.
static int find_all(Automaton *a, AvText *text) {
  int found = 0;
  const char *shown = "";
  AvNode *cur = a->root;
  av_nodes_pointer(a->nodes, "cur", cur);
  for (int i = 0; i < av_text_size(text); i++) {
    av_text_pointer(text, "i", i);
    const char *letter = av_format("%c", av_text_get(text, i));
    cur = step(a, cur, letter, "cur");
    // Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
    AvNode *hit = a->ends.items[av_node_id(cur)] >= 0 ? cur : a->output.items[av_node_id(cur)];
    while (hit != NULL) {
      const char *pattern = a->patterns[a->ends.items[av_node_id(hit)]];
      int start = i - (int)strlen(pattern) + 1;
      found++;
      shown = av_format("%s%s%s at %d", shown, shown[0] != '\0' ? ", " : "", pattern, start);
      av_nodes_pointer(a->nodes, "hit", hit);
      av_text_range(text, "match", start, i);
      av_set(a->t, "matches", av_str(shown));
      hit = a->output.items[av_node_id(hit)];
    }
    if (a->ends.items[av_node_id(cur)] >= 0 || a->output.items[av_node_id(cur)] != NULL) {
      av_nodes_drop(a->nodes, "hit");
    }
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  const AvJson *list = av_get(input, "patterns");
  const char **patterns = av_as_strs(list);
  Automaton automaton;
  build(&automaton, patterns, av_len(list), t);
  int found = find_all(&automaton, text);
  if (found == 0) av_note(t, "None of the patterns occurs in the text");
}

ALGOVIZ_TOPIC("strings/aho-corasick", run);
