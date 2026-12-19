// Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time.
#include "algoviz/topic.h"

enum { kLen = 0, kLink = 1 };  // the columns of the table of states

typedef AV_VEC(AvNode *) NodeVec;

// States joined by transitions, each labelled with a character.
//
// A state stands for a set of substrings that end at the same places in the text. `len` is
// the length of the longest of them, and the suffix `link` leads to the state of the longest
// suffix that ends at more places. Reading a substring from state 0 along the transitions
// always ends in a state; reading anything else falls off.
typedef struct {
  AvTracer *t;
  AvGrid *table;
  AvNodes *graph;
  char alphabet[257];
  NodeVec nodes;  // node s is state s
  int last;
} SuffixAutomaton;

// One row for each of the most states a text of n characters can need.
static const char **row_labels(int n, int *count) {
  *count = n + 1 > 2 * n - 1 ? n + 1 : 2 * n - 1;
  const char **labels = AV_NEW(const char *, *count);
  for (int s = 0; s < *count; s++) labels[s] = av_format("%d", s);
  return labels;
}

static int new_state(SuffixAutomaton *a, int length) {
  AvNode *node = av_nodes_create(a->graph, a->nodes.len);
  av_push(&a->nodes, node);
  av_grid_set(a->table, av_node_id(node), kLen, length);
  return av_node_id(node);
}

static void init_automaton(SuffixAutomaton *a, const AvText *text, AvTracer *t) {
  *a = (SuffixAutomaton){.t = t};
  int rows;
  const char **labels = row_labels(av_text_size(text), &rows);
  a->table = av_table(t, "states", labels, rows, ((const char *[]){"len", "link"}), 2);
  a->graph = av_nodes(t, "automaton", "tree");
  bool present[256] = {false};
  for (const char *p = av_text_str(text); *p != '\0'; p++) present[(unsigned char)*p] = true;
  int count = 0;
  for (int c = 1; c < 256; c++) {
    if (present[c]) a->alphabet[count++] = (char)c;
  }
  a->alphabet[count] = '\0';
  a->last = new_state(a, 0);  // state 0 stands for the empty string
  av_grid_set(a->table, 0, kLink, -1);
}

// The suffix link of state p, shown by moving the pointer `name` there (-1 from state 0).
static int follow(SuffixAutomaton *a, int p, const char *name) {
  p = av_grid_get(a->table, p, kLink);
  if (p >= 0) {
    av_nodes_pointer(a->graph, name, a->nodes.items[p]);
  }
  return p;
}

// Add one character to the end of the text read so far.
static void extend(SuffixAutomaton *a, char ch) {
  const char *letter = av_format("%c", ch);
  int last_len = av_grid_get(a->table, a->last, kLen);
  int cur = new_state(a, last_len + 1);
  av_nodes_pointer(a->graph, "cur", a->nodes.items[cur]);
  // Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
  int p = a->last;
  av_nodes_pointer(a->graph, "p", a->nodes.items[p]);
  while (p >= 0 && av_node_child(a->nodes.items[p], letter) == NULL) {
    av_node_set_child(a->nodes.items[p], letter, a->nodes.items[cur]);
    p = follow(a, p, "p");
  }
  if (p < 0) {
    av_grid_set(a->table, cur, kLink, 0);  // no shorter suffix occurred before: link to the empty string
  } else {
    int q = av_node_id(av_node_child(a->nodes.items[p], letter));
    av_nodes_pointer(a->graph, "q", a->nodes.items[q]);
    int p_len = av_grid_get(a->table, p, kLen);
    int q_len = av_grid_get(a->table, q, kLen);
    if (p_len + 1 == q_len) {
      av_grid_set(a->table, cur, kLink, q);  // q's longest string is exactly the suffix: link to it
    } else {
      // q also holds longer strings that do not end here: split off a clone for the shorter ones.
      int clone = new_state(a, p_len + 1);
      av_nodes_pointer(a->graph, "clone", a->nodes.items[clone]);
      int q_link = av_grid_get(a->table, q, kLink);
      av_grid_set(a->table, clone, kLink, q_link);
      for (const char *c = a->alphabet; *c != '\0'; c++) {
        const char *other = av_format("%c", *c);
        AvNode *target = av_node_child(a->nodes.items[q], other);
        if (target != NULL) {
          av_node_set_child(a->nodes.items[clone], other, target);
        }
      }
      while (p >= 0 && av_node_child(a->nodes.items[p], letter) == a->nodes.items[q]) {
        av_node_set_child(a->nodes.items[p], letter, a->nodes.items[clone]);
        p = follow(a, p, "p");
      }
      av_grid_set(a->table, q, kLink, clone);
      av_grid_set(a->table, cur, kLink, clone);
      av_nodes_drop(a->graph, "clone");
    }
    av_nodes_drop(a->graph, "q");
  }
  av_nodes_drop(a->graph, "p");
  a->last = cur;
  av_nodes_pointer(a->graph, "last", a->nodes.items[cur]);
}

// The states of the text's suffixes: last, and everything along its suffix links.
static void mark_suffixes(SuffixAutomaton *a) {
  int p = a->last;
  while (p > 0) {
    av_node_mark(a->nodes.items[p], "done");
    p = av_grid_get(a->table, p, kLink);
  }
}

// Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one.
static int count_distinct(SuffixAutomaton *a) {
  int total = 0;
  for (int s = 1; s < a->nodes.len; s++) {
    int longest = av_grid_get(a->table, s, kLen);
    int link = av_grid_get(a->table, s, kLink);
    int shortest = av_grid_get(a->table, link, kLen) + 1;
    total += longest - shortest + 1;
    av_set(a->t, "distinct substrings", av_int(total));
  }
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  SuffixAutomaton automaton;
  init_automaton(&automaton, text, t);
  for (int i = 0; i < av_text_size(text); i++) {
    av_text_pointer(text, "i", i);
    extend(&automaton, av_text_get(text, i));
    av_text_range(text, "read", 0, i);
  }
  av_text_pointer(text, "i", -1);
  av_nodes_drop(automaton.graph, "cur");
  av_note(t, "Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in");
  mark_suffixes(&automaton);
  count_distinct(&automaton);
}

ALGOVIZ_TOPIC("strings/suffix-automaton", run);
