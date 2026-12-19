// Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// Join the trees of a forest, two at a time, into one Huffman tree and return its root.
//
// Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
static AvNode *build_tree(const char *symbols, const int *frequencies, AvNodes *forest, AvTracer *t) {
  NodeList made = {0};  // every node by its number, which is the order of creation
  // Node numbers, lightest tree first; ties go to the older node.
  AvPriorityQueue *pending = av_priority_queue(t, "pending", NULL);
  const int n = (int)strlen(symbols);
  for (int k = 0; k < n; k++) {
    AvNode *leaf = av_nodes_create_label(forest, frequencies[k], av_format("%c", symbols[k]));
    av_node_note(leaf, av_format("%d", frequencies[k]));
    av_push(&made, leaf);
    av_priority_queue_push(pending, av_node_id(leaf), frequencies[k]);
  }

  while (av_priority_queue_size(pending) > 1) {
    AvNode *first = made.items[av_priority_queue_pop(pending)];
    const int lighter = av_node_value(first);
    AvNode *second = made.items[av_priority_queue_pop(pending)];
    const int heavier = av_node_value(second);
    AvNode *parent = av_nodes_create(forest, lighter + heavier);  // the two lightest trees become one
    av_node_set_left(parent, first);
    av_node_set_right(parent, second);
    av_push(&made, parent);
    av_priority_queue_push(pending, av_node_id(parent), lighter + heavier);
  }
  AvNode *root = made.items[av_priority_queue_pop(pending)];
  av_nodes_pointer(forest, "root", root);
  return root;
}

// Read the codes off the tree: a step to the left is a 0, a step to the right is a 1.
// codes[c] is the code of symbol c.
static void assign_codes(AvNode *node, const char *code, const char **codes, const char *symbols) {
  if (av_node_left(node) == NULL) {  // a leaf: the path that led here is its symbol's code
    const char *word = code[0] == '\0' ? "0" : code;  // a lone symbol still needs one bit
    codes[(unsigned char)symbols[av_node_id(node)]] = word;
    av_node_note(node, word);
    av_node_mark(node, "done");
    return;
  }
  assign_codes(av_node_left(node), av_format("%s0", code), codes, symbols);
  assign_codes(av_node_right(node), av_format("%s1", code), codes, symbols);
}

// Return the message written in the codes of every symbol, which are written to codes.
//
// The message may use only the given symbols.
static const char *huffman(const char *symbols, const int *frequencies, const char *message, const char **codes,
                           AvTracer *t) {
  AvNodes *forest = av_nodes(t, "tree", "tree");
  AvNode *root = build_tree(symbols, frequencies, forest, t);
  assign_codes(root, "", codes, symbols);

  const int n = (int)strlen(symbols);
  int total = 0;  // the bits needed for a text in which every symbol appears as often as its frequency says
  int fixed = 0;  // the same text with a code of equal length for every symbol
  int width = 1;
  while ((1 << width) < n) {
    width++;
  }
  for (int k = 0; k < n; k++) {
    total += frequencies[k] * (int)strlen(codes[(unsigned char)symbols[k]]);
    fixed += frequencies[k] * width;
  }
  av_set(t, "bits", av_int(total));
  av_set(t, "fixed-length bits", av_int(fixed));

  AvText *text = av_text(t, "text", message);
  AvText *code = av_text(t, "code", "");
  for (int i = 0; i < av_text_size(text); i++) {
    const char symbol = av_text_get(text, i);
    av_text_append(code, codes[(unsigned char)symbol]);
  }
  return av_text_str(code);
}

static void run(const AvJson *input, AvTracer *t) {
  const char **codes = AV_NEW(const char *, 256);
  huffman(av_get_str(input, "symbols"), av_as_ints(av_get(input, "frequencies")), av_get_str(input, "message"), codes,
          t);
}

ALGOVIZ_TOPIC("dynamic-programming/huffman-coding", run);
