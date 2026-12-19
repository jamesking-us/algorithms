// LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeVec;

// The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.
//
// The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
// one character longer is a child of it, reached through a link named by that character.
typedef struct {
  AvNodes *nodes;
  AvNode *root;
  AvStrs phrases;  // by code
  NodeVec by_code;
} Dictionary;

static int dictionary_size(const Dictionary *d) { return d->phrases.len; }

// Give the phrase of `parent` followed by `ch` the next free code.
static AvNode *add(Dictionary *d, AvNode *parent, char ch) {
  int code = dictionary_size(d);
  const char *phrase = av_format("%s%c", parent == d->root ? "" : d->phrases.items[av_node_peek(parent)], ch);
  AvNode *node = av_nodes_create_label(d->nodes, code, phrase);
  av_node_note(node, av_format("%d", code));
  av_node_set_child(parent, av_format("%c", ch), node);
  av_push(&d->phrases, phrase);
  av_push(&d->by_code, node);
  return node;
}

static void init_dictionary(Dictionary *d, const char *alphabet, AvTracer *t) {
  *d = (Dictionary){0};
  d->nodes = av_nodes(t, "dictionary", "tree");
  d->root = av_nodes_create_label(d->nodes, -1, "·");
  for (const char *p = alphabet; *p != '\0'; p++) add(d, d->root, *p);
}

// Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character.
static int compress(AvText *source, Dictionary *dictionary, AvList *output) {
  AvNodes *nodes = dictionary->nodes;
  int n = av_text_size(source);
  int start = 0;  // where the current phrase begins
  char first = av_text_get(source, 0);
  AvNode *node = av_node_child(dictionary->root, av_format("%c", first));
  av_nodes_pointer(nodes, "phrase", node);
  av_text_range(source, "phrase", 0, 0);
  for (int i = 1; i < n; i++) {
    char ch = av_text_get(source, i);
    AvNode *longer = av_node_child(node, av_format("%c", ch));
    if (longer != NULL) {
      node = longer;  // the phrase so far, one character longer, is known: keep going
      av_nodes_pointer(nodes, "phrase", node);
      av_text_range(source, "phrase", start, i);
      continue;
    }
    int code = av_node_value(node);
    av_list_append(output, code);  // the longest known phrase ends before i: send its code
    av_text_range(source, "sent", 0, i - 1);
    add(dictionary, node, ch);
    start = i;
    node = av_node_child(dictionary->root, av_format("%c", ch));
    av_nodes_pointer(nodes, "phrase", node);
    av_text_range(source, "phrase", i, i);
  }
  int code = av_node_value(node);
  av_list_append(output, code);
  av_text_range(source, "sent", 0, n - 1);
  av_text_range(source, "phrase", 0, -1);
  av_nodes_drop(nodes, "phrase");
  return av_list_size(output);
}

// Rebuild the text and, one step behind the encoder, the same dictionary.
//
// The decoder starts knowing only the single characters, marked as learned. Each code
// teaches it one more phrase: the phrase before followed by the first character of this one.
static const char *decompress(AvList *codes, Dictionary *dictionary, int alphabet_size, AvText *decoded, AvTracer *t) {
  AvNodes *nodes = dictionary->nodes;
  for (int code = 0; code < alphabet_size; code++) av_node_mark(dictionary->by_code.items[code], "visited");
  int known = alphabet_size;
  const char *previous = "";
  for (int k = 0; k < av_list_size(codes); k++) {
    int code = av_list_get(codes, k);
    av_set(t, "code", av_int(code));
    const char *phrase;
    if (code < known) {
      phrase = dictionary->phrases.items[code];
    } else {
      // The encoder added this code just before sending it: the phrase before, plus its own first character.
      av_notef(t, "Code %d is not known yet: it can only be %s plus its own first character, %c", code, previous,
               previous[0]);
      phrase = av_format("%s%c", previous, previous[0]);
    }
    av_nodes_pointer(nodes, "code", dictionary->by_code.items[code]);
    av_text_append(decoded, phrase);
    if (previous[0] != '\0') {
      // learned: the phrase before plus the first character of this one
      av_node_mark(dictionary->by_code.items[known], "visited");
      known++;
    }
    previous = phrase;
  }
  av_nodes_drop(nodes, "code");
  av_set(t, "code", av_null());
  av_notef(t, "The decoder rebuilt the text and learned the same %d phrases", dictionary_size(dictionary));
  return av_text_str(decoded);
}

static int compare_chars(const void *a, const void *b) {
  return (int)*(const unsigned char *)a - (int)*(const unsigned char *)b;
}

static void run(const AvJson *input, AvTracer *t) {
  const char *text = av_get_str(input, "text");
  char *alphabet = av_strdup(text);  // a real coder starts with all 256 byte values
  int n = (int)strlen(alphabet);
  av_sort(alphabet, n, 1, compare_chars);
  int size = 0;
  for (int k = 0; k < n; k++) {
    if (size == 0 || alphabet[size - 1] != alphabet[k]) alphabet[size++] = alphabet[k];
  }
  alphabet[size] = '\0';
  av_legend(t, "visited", "Learned");
  AvText *source = av_text(t, "input", text);
  Dictionary dictionary;
  init_dictionary(&dictionary, alphabet, t);
  AvList *output = av_list(t, "output", NULL);
  int codes = compress(source, &dictionary, output);
  av_notef(t, "%d characters became %d codes", (int)strlen(text), codes);
  AvText *decoded = av_text(t, "decoded", "");
  decompress(output, &dictionary, size, decoded, t);
}

ALGOVIZ_TOPIC("strings/lzw-compression", run);
