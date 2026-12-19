// CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.
#include "algoviz/topic.h"

typedef struct {
  int head, left, right;  // head -> left right
} Binary;

typedef struct {
  int head;  // head -> terminal
  char terminal;
} Unary;

// One row per nonterminal and one column per piece of the sentence, shortest pieces first.
// A 1 in row A, column "aab" means that A derives "aab".
static const char **pieces(const char *sentence, int *count) {
  const int n = (int)strlen(sentence);
  const char **out = AV_NEW(const char *, n * (n + 1) / 2);
  int k = 0;
  for (int length = 1; length <= n; length++) {
    for (int start = 0; start + length <= n; start++) {
      out[k++] = av_format("%.*s", length, sentence + start);
    }
  }
  *count = k;
  return out;
}

// A grammar in Chomsky normal form. Every rule is either A -> B C (`binary`, as indices into
// `nonterminals`) or A -> a (`unary`: a nonterminal index and one character). The first
// nonterminal is the start symbol.
typedef struct {
  AvTracer *t;
  const char *const *nonterminals;
  const Binary *binary;
  int binary_count;
  const Unary *unary;
  int unary_count;
  int n;
  AvGrid *derives;
  AvText *words;
} Parser;

static Parser make_parser(AvTracer *t, const char *const *nonterminals, int nonterminal_count, const Binary *binary,
                          int binary_count, const Unary *unary, int unary_count, const char *sentence) {
  Parser p = {t, nonterminals, binary, binary_count, unary, unary_count, (int)strlen(sentence), NULL, NULL};
  int columns;
  const char **cols = pieces(sentence, &columns);
  p.derives = av_table(t, "derives", nonterminals, nonterminal_count, cols, columns);
  p.words = av_text(t, "sentence", sentence);
  return p;
}

// The column of the piece that starts at `start` and is `length` characters long.
static int column(const Parser *p, int start, int length) {
  int before = 0;
  for (int shorter = 1; shorter < length; shorter++) {
    before += p->n - shorter + 1;  // the number of pieces that are `shorter` long
  }
  return before + start;
}

// Hang below `node` one way in which nonterminal `head` derives the piece, and mark the cells it uses.
static void grow(Parser *p, AvNodes *tree, AvNode *node, int head, int start, int length) {
  av_grid_mark(p->derives, head, column(p, start, length), "path");
  if (length == 1) {
    AvNode *leaf = av_nodes_create_label(tree, 0, av_format("%c", av_text_peek(p->words, start)));
    av_node_set_children(node, &leaf, 1);
    return;
  }
  for (int split = 1; split < length; split++) {
    const int first = column(p, start, split);
    const int rest = column(p, start + split, length - split);
    for (int r = 0; r < p->binary_count; r++) {
      const Binary rule = p->binary[r];
      if (rule.head == head && av_grid_value(p->derives, rule.left, first) == 1 &&
          av_grid_value(p->derives, rule.right, rest) == 1) {
        AvNode *left_node = av_nodes_create_label(tree, 0, p->nonterminals[rule.left]);
        AvNode *right_node = av_nodes_create_label(tree, 0, p->nonterminals[rule.right]);
        av_node_set_children(node, ((AvNode *[]){left_node, right_node}), 2);
        grow(p, tree, left_node, rule.left, start, split);
        grow(p, tree, right_node, rule.right, start + split, length - split);
        return;
      }
    }
  }
}

// Fill the table and report whether the start symbol derives the whole sentence.
static bool parse(Parser *p) {
  for (int start = 0; start < p->n; start++) {
    const char ch = av_text_get(p->words, start);
    for (int r = 0; r < p->unary_count; r++) {
      const Unary rule = p->unary[r];
      if (rule.terminal == ch) {
        av_grid_set(p->derives, rule.head, column(p, start, 1), 1);
      }
    }
  }

  for (int length = 2; length <= p->n; length++) {
    for (int start = 0; start + length <= p->n; start++) {
      const int piece = column(p, start, length);
      for (int split = 1; split < length; split++) {  // the first `split` characters, then the rest
        av_text_range(p->words, "left", start, start + split - 1);
        av_text_range(p->words, "right", start + split, start + length - 1);
        const int first = column(p, start, split);
        const int rest = column(p, start + split, length - split);
        for (int r = 0; r < p->binary_count; r++) {
          const Binary rule = p->binary[r];
          if (av_grid_value(p->derives, rule.head, piece) == 0 && av_grid_get(p->derives, rule.left, first) == 1 &&
              av_grid_get(p->derives, rule.right, rest) == 1) {
            av_grid_set(p->derives, rule.head, piece, 1);  // head -> left right fits this split
          }
        }
      }
    }
  }
  av_text_range(p->words, "left", 1, 0);
  av_text_range(p->words, "right", 1, 0);

  const int whole = column(p, 0, p->n);
  if (av_grid_value(p->derives, 0, whole) == 0) {
    av_grid_mark(p->derives, 0, whole, "rejected");
    av_set(p->t, "accepted", av_str("no"));
    return false;
  }
  av_set(p->t, "accepted", av_str("yes"));
  AvNodes *tree = av_nodes(p->t, "parse tree", "tree");
  AvNode *root = av_nodes_create_label(tree, 0, p->nonterminals[0]);
  grow(p, tree, root, 0, 0, p->n);
  return true;
}

// The grammar in one line, such as "S -> A B | B C; A -> a".
static const char *describe(const char *const *nonterminals, int nonterminal_count, const Binary *binary,
                            int binary_count, const Unary *unary, int unary_count) {
  const char *out = "";
  for (int k = 0; k < nonterminal_count; k++) {
    AvStrs options = {0};
    for (int r = 0; r < binary_count; r++) {
      if (binary[r].head == k) {
        av_push(&options, av_format("%s %s", nonterminals[binary[r].left], nonterminals[binary[r].right]));
      }
    }
    for (int r = 0; r < unary_count; r++) {
      if (unary[r].head == k) av_push(&options, av_format("%c", unary[r].terminal));
    }
    if (options.len == 0) continue;
    if (out[0] != '\0') out = av_format("%s; ", out);
    out = av_format("%s%s ->", out, nonterminals[k]);
    for (int i = 0; i < options.len; i++) {
      out = av_format("%s%s%s", out, i == 0 ? " " : " | ", options.items[i]);
    }
  }
  return out;
}

static int index_of(const char *const *names, int count, const char *name) {
  int k = 0;
  while (k < count && strcmp(names[k], name) != 0) k++;
  return k;
}

// Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
// ["A", "a"] is A -> a. The sentence has at least one character.
static bool cyk(const char *const *nonterminals, int count, const AvJson *binary, const AvJson *unary,
                const char *sentence, AvTracer *t) {
  const int binary_count = av_len(binary);
  Binary *binary_rules = AV_NEW(Binary, binary_count);
  for (int r = 0; r < binary_count; r++) {
    const AvJson *rule = av_at(binary, r);
    binary_rules[r] = (Binary){index_of(nonterminals, count, av_at_str(rule, 0)),
                               index_of(nonterminals, count, av_at_str(rule, 1)),
                               index_of(nonterminals, count, av_at_str(rule, 2))};
  }
  const int unary_count = av_len(unary);
  Unary *unary_rules = AV_NEW(Unary, unary_count);
  for (int r = 0; r < unary_count; r++) {
    const AvJson *rule = av_at(unary, r);
    unary_rules[r] = (Unary){index_of(nonterminals, count, av_at_str(rule, 0)), av_at_str(rule, 1)[0]};
  }
  av_notef(t, "Grammar: %s", describe(nonterminals, count, binary_rules, binary_count, unary_rules, unary_count));
  Parser p = make_parser(t, nonterminals, count, binary_rules, binary_count, unary_rules, unary_count, sentence);
  return parse(&p);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *nonterminals = av_get(input, "nonterminals");
  cyk(av_as_strs(nonterminals), av_len(nonterminals), av_get(input, "binary"), av_get(input, "unary"),
      av_get_str(input, "sentence"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/cyk-parsing", run);
