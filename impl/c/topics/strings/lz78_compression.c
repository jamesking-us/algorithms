// LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character.
#include "algoviz/topic.h"

enum { kIndex = 0, kChar = 1 };   // the rows of the output table: one column for each pair sent
static const char *const kNone = "-";  // the character of a last pair that has none: the input ended inside a known phrase

// One pair sent: the number of a known phrase and the character after it ("" for none).
typedef struct {
  int index;
  const char *ch;
} Pair;

typedef AV_VEC(Pair) Pairs;
typedef AV_VEC(AvNode *) NodeVec;

// The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.
//
// Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
// reached through a link named by that character.
typedef struct {
  AvNodes *nodes;
  AvNode *root;
  AvStrs phrases;  // by number
  NodeVec by_index;
} Dictionary;

static void init_dictionary(Dictionary *d, AvTracer *t) {
  *d = (Dictionary){0};
  d->nodes = av_nodes(t, "dictionary", "tree");
  d->root = av_nodes_create_label(d->nodes, 0, "·");
  av_node_note(d->root, "0");
  av_push(&d->phrases, "");
  av_push(&d->by_index, d->root);
}

// Give the phrase of `parent` followed by `ch` the next number.
static AvNode *add(Dictionary *d, AvNode *parent, char ch) {
  int index = d->phrases.len;
  const char *phrase = av_format("%s%c", d->phrases.items[av_node_peek(parent)], ch);
  AvNode *node = av_nodes_create_label(d->nodes, index, phrase);
  av_node_note(node, av_format("%d", index));
  av_node_set_child(parent, av_format("%c", ch), node);
  av_push(&d->phrases, phrase);
  av_push(&d->by_index, node);
  return node;
}

// Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary.
static Pairs compress(AvText *source, Dictionary *dictionary, AvGrid *output) {
  AvNodes *nodes = dictionary->nodes;
  Pairs pairs = {0};
  int n = av_text_size(source);
  int start = 0;  // where the current phrase begins
  AvNode *node = dictionary->root;
  av_nodes_pointer(nodes, "phrase", node);
  for (int i = 0; i < n; i++) {
    char ch = av_text_get(source, i);
    AvNode *longer = av_node_child(node, av_format("%c", ch));
    if (longer != NULL) {
      node = longer;  // the phrase so far, one character longer, is known: keep going
      av_nodes_pointer(nodes, "phrase", node);
      av_text_range(source, "phrase", start, i);
      continue;
    }
    // The longest known phrase followed by ch is new: send it as a pair and learn it.
    int index = av_node_value(node);
    int column = pairs.len;
    av_grid_set(output, kIndex, column, index);
    av_grid_set_text(output, kChar, column, av_format("%c", ch));
    av_push(&pairs, (Pair){index, av_format("%c", ch)});
    add(dictionary, node, ch);
    av_text_range(source, "encoded part", 0, i);
    if (i > start) {
      av_text_range(source, "phrase", 0, -1);
    }
    start = i + 1;
    node = dictionary->root;
    av_nodes_pointer(nodes, "phrase", node);
  }
  if (node != dictionary->root) {
    // The input ended inside a phrase that is already known: send its number with no character.
    int index = av_node_value(node);
    int column = pairs.len;
    av_grid_set(output, kIndex, column, index);
    av_grid_set_text(output, kChar, column, kNone);
    av_push(&pairs, (Pair){index, ""});
    av_text_range(source, "encoded part", 0, n - 1);
    av_text_range(source, "phrase", 0, -1);
  }
  av_nodes_drop(nodes, "phrase");
  return pairs;
}

// Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase `index` plus the character.
static const char *decompress(AvGrid *output, const Pairs *pairs, Dictionary *dictionary, AvText *decoded, AvTracer *t) {
  AvNodes *nodes = dictionary->nodes;
  av_node_mark(dictionary->root, "visited");
  for (int k = 0; k < pairs->len; k++) {
    int index = av_grid_get(output, kIndex, k);
    av_grid_get(output, kChar, k);
    const char *ch = pairs->items[k].ch;  // the table shows the character; the pairs keep it
    av_nodes_pointer(nodes, "pair", dictionary->by_index.items[index]);
    av_text_append(decoded, av_format("%s%s", dictionary->phrases.items[index], ch));
    if (ch[0] != '\0') {
      av_node_mark(dictionary->by_index.items[k + 1], "visited");  // learned: phrase `index` followed by ch
    }
  }
  av_nodes_drop(nodes, "pair");
  av_notef(t, "The decoder rebuilt the text and learned the same %d phrases", dictionary->phrases.len - 1);
  return av_text_str(decoded);
}

static void run(const AvJson *input, AvTracer *t) {
  const char *text = av_get_str(input, "text");
  av_legend(t, "visited", "Learned");
  AvText *source = av_text(t, "input", text);
  Dictionary dictionary;
  init_dictionary(&dictionary, t);
  // At most one pair per character, so the output has room for as many pairs as the input has characters.
  int n = (int)strlen(text);
  const char **columns = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) columns[k] = av_format("%d", k + 1);
  AvGrid *output = av_table(t, "output", ((const char *[]){"index", "char"}), 2, columns, n);
  Pairs pairs = compress(source, &dictionary, output);
  av_notef(t, "%d characters became %d pairs", n, pairs.len);
  AvText *decoded = av_text(t, "decoded", "");
  decompress(output, &pairs, &dictionary, decoded, t);
}

ALGOVIZ_TOPIC("strings/lz78-compression", run);
