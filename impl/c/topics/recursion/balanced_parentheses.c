// Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//
// Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
// With `prune` false the second rule becomes "while fewer than n have been closed", and every
// complete string has to be checked at the end instead.
#include "algoviz/topic.h"

typedef struct {
  int n;
  bool prune;
  AvText *prefix;  // the string built so far, edited in place
  AvNodes *tree;   // one node per prefix tried: "(" to the left, ")" to the right
  AvTracer *t;
  AvStrs found;
} Generator;

// Read the string left to right: is no ")" ever without an earlier "(" to match?
static bool balanced(Generator *g) {
  int depth = 0;
  for (int i = 0; i < av_text_size(g->prefix); i++) {
    depth += av_text_get(g->prefix, i) == '(' ? 1 : -1;
    if (depth < 0) return false;
  }
  return true;
}

static void extend(Generator *g, AvNode *node, char bracket, int opened, int closed);

static void generate(Generator *g, AvNode *node, int opened, int closed) {
  av_enter_with(g->t, "generate", {"open", av_int(opened)}, {"close", av_int(closed)});
  if (opened + closed == 2 * g->n) {
    if (g->prune || balanced(g)) {
      av_node_mark(node, "done");
      av_push(&g->found, av_strdup(av_text_str(g->prefix)));
      av_set(g->t, "found", av_int(g->found.len));
    } else {
      av_node_mark(node, "rejected");
    }
    av_exit(g->t);
    return;
  }
  if (opened < g->n) {
    extend(g, node, '(', opened + 1, closed);
  }
  const int limit = g->prune ? opened : g->n;
  if (closed < limit) {
    extend(g, node, ')', opened, closed + 1);
  }
  av_exit(g->t);
}

// Append the bracket, explore everything that follows it, then take it off again.
static void extend(Generator *g, AvNode *node, char bracket, int opened, int closed) {
  const char *text = av_format("%c", bracket);
  AvNode *child = av_nodes_create_label(g->tree, 0, text);
  if (bracket == '(') {
    av_node_set_left(node, child);
  } else {
    av_node_set_right(node, child);
  }
  av_text_append(g->prefix, text);
  generate(g, child, opened, closed);
  av_text_remove(g->prefix, av_text_size(g->prefix) - 1, 1);  // backtrack
}

// Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")").
static AvStrs balanced_parentheses(int n, bool prune, AvTracer *t) {
  AvText *prefix = av_text(t, "prefix", "");
  AvNodes *tree = av_nodes(t, "choices", "tree");
  Generator generator = {n, prune, prefix, tree, t, {0}};
  AvNode *root = av_nodes_create_label(tree, 0, "*");
  generate(&generator, root, 0, 0);
  return generator.found;
}

static void run(const AvJson *input, AvTracer *t) {
  const bool prune = av_has(input, "prune") ? av_get_bool(input, "prune") : true;
  balanced_parentheses((int)av_get_int(input, "n"), prune, t);
}

ALGOVIZ_TOPIC("recursion/balanced-parentheses", run);
