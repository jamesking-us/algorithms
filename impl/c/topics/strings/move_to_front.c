// Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front.
#include "algoviz/topic.h"

// A linked list of the symbols in the given order. Returns its head.
static AvNode *symbol_list(const char *alphabet, AvNodes *symbols) {
  AvNode *head = av_nodes_create_label(symbols, alphabet[0], av_format("%c", alphabet[0]));
  AvNode *last = head;
  for (size_t k = 1; k < strlen(alphabet); k++) {
    AvNode *node = av_nodes_create_label(symbols, alphabet[k], av_format("%c", alphabet[k]));
    av_node_set_next(last, node);
    last = node;
  }
  av_nodes_pointer(symbols, "head", head);
  return head;
}

// Unlink `node`, which follows `before`, and link it in at the front. Returns the new head.
static AvNode *to_front(AvNodes *symbols, AvNode *head, AvNode *before, AvNode *node) {
  if (before == NULL) return head;  // it is the head already
  av_node_set_next(before, av_node_next(node));
  av_node_set_next(node, head);
  av_nodes_pointer(symbols, "head", node);
  return node;
}

// Write the place of each character in the list, which changes as it goes. Returns the list's final head.
//
// The places are written as digits, so the list may hold at most ten symbols.
static AvNode *encode(AvText *source, AvNodes *symbols, AvNode *head, AvText *output) {
  for (int i = 0; i < av_text_size(source); i++) {
    char ch = av_text_get(source, i);
    AvNode *before = NULL;
    AvNode *node = head;
    int index = 0;
    av_nodes_pointer(symbols, "cur", node);
    while (av_node_value(node) != ch) {  // walk down the list until the character is found
      before = node;
      node = av_node_next(node);
      index++;
      av_nodes_pointer(symbols, "cur", node);
    }
    av_text_append(output, av_format("%d", index));
    head = to_front(symbols, head, before, node);
    av_text_mark(source, i, "done");
  }
  av_nodes_drop(symbols, "cur");
  return head;
}

// Undo the coding with a list that starts the same way and makes exactly the same moves.
static const char *decode(AvText *output, AvNodes *symbols, AvNode *head, AvText *decoded) {
  for (int k = 0; k < av_text_size(output); k++) {
    int index = av_text_get(output, k) - '0';
    AvNode *before = NULL;
    AvNode *node = head;
    av_nodes_pointer(symbols, "cur", node);
    for (int step = 0; step < index; step++) {
      before = node;
      node = av_node_next(node);
      av_nodes_pointer(symbols, "cur", node);
    }
    av_text_append(decoded, av_format("%c", (char)av_node_value(node)));
    head = to_front(symbols, head, before, node);
  }
  av_nodes_drop(symbols, "cur");
  return av_text_str(decoded);
}

// Free every node of the list.
static void release(AvNodes *symbols, AvNode *head) {
  av_nodes_drop(symbols, "head");
  AvNode *node = head;
  while (node != NULL) {
    AvNode *after = av_node_next(node);
    av_nodes_free(symbols, node);
    node = after;
  }
}

static int compare_chars(const void *a, const void *b) {
  return (int)*(const unsigned char *)a - (int)*(const unsigned char *)b;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Encoded");
  AvText *source = av_text(t, "input", av_get_str(input, "text"));
  AvText *output = av_text(t, "output", "");
  av_text_align(output, source, 0);
  char *alphabet = av_strdup(av_text_str(source));  // a real coder starts with all 256 byte values
  int n = (int)strlen(alphabet);
  av_sort(alphabet, n, 1, compare_chars);
  int size = 0;
  for (int k = 0; k < n; k++) {
    if (size == 0 || alphabet[size - 1] != alphabet[k]) alphabet[size++] = alphabet[k];
  }
  alphabet[size] = '\0';
  AvNodes *symbols = av_nodes(t, "symbols", "list");
  AvNode *head = encode(source, symbols, symbol_list(alphabet, symbols), output);
  int zeros = 0;
  for (const char *p = av_text_str(output); *p != '\0'; p++) zeros += *p == '0';
  av_notef(t, "Zeros, each the same character as the one before: %d of %d", zeros, av_text_size(output));
  release(symbols, head);
  av_note(t, "The decoder starts from the same list as the encoder did");
  AvText *decoded = av_text(t, "decoded", "");
  decode(output, symbols, symbol_list(alphabet, symbols), decoded);
  av_notef(t, "Making the same moves, the decoder got back %s", av_text_str(decoded));
}

ALGOVIZ_TOPIC("strings/move-to-front", run);
