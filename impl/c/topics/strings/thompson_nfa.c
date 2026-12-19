// Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once.
#include "algoviz/topic.h"

typedef enum { KIND_CHAR, KIND_CAT, KIND_ALT, KIND_STAR, KIND_PLUS, KIND_OPT } Kind;

static int max_int(int a, int b) { return a > b ? a : b; }

// A node of the expression's syntax tree.
typedef struct Tree Tree;
struct Tree {
  Kind kind;
  int at;  // where its character or operator stands in the expression; -1 for Cat
  Tree *left;
  Tree *right;
  int state;   // the state made for it; Cat makes none
  int width;   // the room its states take in the drawing: columns,
  int height;  // and half rows
};

static Tree *new_tree(Kind kind, int at, Tree *l, Tree *r) {
  Tree *tree = AV_NEW(Tree, 1);
  *tree = (Tree){.kind = kind, .at = at, .left = l, .right = r, .state = -1};
  if (kind == KIND_CHAR) {
    tree->width = 1;
    tree->height = 2;
  } else if (kind == KIND_CAT) {  // side by side
    tree->width = l->width + r->width;
    tree->height = max_int(l->height, r->height);
  } else if (kind == KIND_ALT) {  // the split state, then one side above the other
    tree->width = 1 + max_int(l->width, r->width);
    tree->height = l->height + r->height;
  } else {  // a repetition: the split state under the body
    tree->width = l->width;
    tree->height = l->height + 2;
  }
  return tree;
}

// Reads an expression made of characters, `|`, `*`, `+`, `?` and parentheses.
//
// alternation = sequence { "|" sequence };  sequence = repeat { repeat };
// repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
// The expression is taken to be well formed.
typedef struct {
  const char *source;
  int pos;
} Parser;

// The next character, or 0 at the end.
static char peek(const Parser *p) { return p->pos < (int)strlen(p->source) ? p->source[p->pos] : '\0'; }

static Tree *alternation(Parser *p);

static Tree *atom(Parser *p) {
  if (peek(p) == '(') {
    p->pos++;
    Tree *tree = alternation(p);
    p->pos++;  // the closing parenthesis
    return tree;
  }
  Tree *tree = new_tree(KIND_CHAR, p->pos, NULL, NULL);
  p->pos++;
  return tree;
}

static Tree *repeat(Parser *p) {
  Tree *tree = atom(p);
  while (peek(p) == '*' || peek(p) == '+' || peek(p) == '?') {
    Kind kind = peek(p) == '*' ? KIND_STAR : peek(p) == '+' ? KIND_PLUS : KIND_OPT;
    tree = new_tree(kind, p->pos, tree, NULL);
    p->pos++;
  }
  return tree;
}

static Tree *sequence(Parser *p) {
  Tree *tree = repeat(p);
  while (peek(p) != '\0' && peek(p) != '|' && peek(p) != ')') {
    Tree *right = repeat(p);
    tree = new_tree(KIND_CAT, -1, tree, right);
  }
  return tree;
}

static Tree *alternation(Parser *p) {
  Tree *tree = sequence(p);
  while (peek(p) == '|') {
    int at = p->pos;
    p->pos++;
    Tree *right = sequence(p);
    tree = new_tree(KIND_ALT, at, tree, right);
  }
  return tree;
}

// A loose arrow: (state, 0) is the state's arrow `out`; (state, 1) is `out1`.
typedef struct {
  int state;
  int which;
} Exit;

typedef AV_VEC(Exit) Exits;

// A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet.
typedef struct {
  int start;
  Exits exits;
} Fragment;

static Exits one_exit(int state, int which) {
  Exits exits = {0};
  av_push(&exits, (Exit){state, which});
  return exits;
}

// The machine. States are numbered from 0 in the order they are made.
//
// A character state reads its character and moves on along `out`. A split state reads
// nothing and moves on along both `out` and `out1`. The accepting state has no arrow.
typedef struct {
  AvText *regex;
  AvGraph *graph;
  AvStrs label;  // what a state shows: its character, its operator, or "ok"
  AV_VEC(char) reads;
  AvInts out;
  AvInts out1;
  AvInts column;  // where the state is drawn
  AvInts row;
  int *seen;  // the last step at which each state was reached
  int start;
  int accept;
} Nfa;

// `reads` is the character the state reads, or 0 if it reads nothing.
static int add_state(Nfa *nfa, const char *label, char reads, int at) {
  av_push(&nfa->label, label);
  av_push(&nfa->reads, reads);
  av_push(&nfa->out, -1);
  av_push(&nfa->out1, -1);
  av_push(&nfa->column, 0);
  av_push(&nfa->row, 0);
  if (at >= 0) {
    av_text_mark(nfa->regex, at, "done");
  }
  return nfa->label.len - 1;
}

// Point every loose arrow at the target.
static void patch(Nfa *nfa, const Exits *exits, int target) {
  for (int k = 0; k < exits->len; k++) {
    if (exits->items[k].which == 0) {
      nfa->out.items[exits->items[k].state] = target;
    } else {
      nfa->out1.items[exits->items[k].state] = target;
    }
  }
}

// Thompson's construction: one case for each kind of node, working upwards from the characters.
static Fragment build(Nfa *nfa, Tree *tree, const char *source) {
  if (tree->kind == KIND_CHAR) {
    int state = add_state(nfa, av_format("%c", source[tree->at]), source[tree->at], tree->at);
    tree->state = state;
    return (Fragment){state, one_exit(state, 0)};
  }
  Fragment left = build(nfa, tree->left, source);
  if (tree->kind == KIND_CAT) {  // left, then right
    Fragment right = build(nfa, tree->right, source);
    patch(nfa, &left.exits, right.start);
    return (Fragment){left.start, right.exits};
  }
  if (tree->kind == KIND_ALT) {  // a split state chooses left or right
    Fragment right = build(nfa, tree->right, source);
    int state = add_state(nfa, "|", '\0', tree->at);
    tree->state = state;
    nfa->out.items[state] = left.start;
    nfa->out1.items[state] = right.start;
    Exits exits = {0};
    for (int k = 0; k < left.exits.len; k++) av_push(&exits, left.exits.items[k]);
    for (int k = 0; k < right.exits.len; k++) av_push(&exits, right.exits.items[k]);
    return (Fragment){state, exits};
  }
  // The three repetitions: a split state either enters the body or leaves.
  int state = add_state(nfa, av_format("%c", source[tree->at]), '\0', tree->at);
  tree->state = state;
  nfa->out.items[state] = left.start;
  if (tree->kind == KIND_OPT) {  // the body once, or not at all
    Exits exits = {0};
    for (int k = 0; k < left.exits.len; k++) av_push(&exits, left.exits.items[k]);
    av_push(&exits, (Exit){state, 1});
    return (Fragment){state, exits};
  }
  patch(nfa, &left.exits, state);  // after the body, back to the choice
  if (tree->kind == KIND_STAR) {   // the choice comes first: the body may be skipped
    return (Fragment){state, one_exit(state, 1)};
  }
  return (Fragment){left.start, one_exit(state, 1)};  // plus: the body comes first
}

// Lay the states out left to right in the order the text meets them, in a box whose corner is given.
//
// The two sides of an alternation go above one another, and the split state of a
// repetition goes under the body it repeats.
static void place(Nfa *nfa, const Tree *tree, int column, int row) {
  if (tree->kind == KIND_CHAR) {
    nfa->column.items[tree->state] = column;
    nfa->row.items[tree->state] = row + 1;
  } else if (tree->kind == KIND_CAT) {
    place(nfa, tree->left, column, row + (tree->height - tree->left->height) / 2);
    place(nfa, tree->right, column + tree->left->width, row + (tree->height - tree->right->height) / 2);
  } else if (tree->kind == KIND_ALT) {
    nfa->column.items[tree->state] = column;
    nfa->row.items[tree->state] = row + tree->height / 2;
    place(nfa, tree->left, column + 1, row);
    place(nfa, tree->right, column + 1, row + tree->left->height);
  } else {
    place(nfa, tree->left, column, row);
    nfa->column.items[tree->state] = tree->kind == KIND_PLUS ? column + tree->width - 1 : column;
    nfa->row.items[tree->state] = row + tree->left->height + 1;
  }
}

// The machine in the standard graph shape. A node's label is what the state reads, or its operator.
static AvJson *drawing(const Nfa *nfa, int columns, int rows) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int s = 0; s < nfa->label.len; s++) {
    double x = 0.04 + 0.92 * nfa->column.items[s] / columns;
    double y = 0.5 + 0.4 * (2 * nfa->row.items[s] - rows) / max_int(1, rows - 2);
    AvJson *node = av_json_object();
    av_json_put(node, "label", av_str(nfa->label.items[s]));
    av_json_put(node, "x", av_real(x));
    av_json_put(node, "y", av_real(y));
    av_json_push(nodes, av_json(node));
    if (nfa->out.items[s] >= 0) av_json_push(edges, av_int_list(((int[]){s, nfa->out.items[s]}), 2));
    if (nfa->out1.items[s] >= 0) av_json_push(edges, av_int_list(((int[]){s, nfa->out1.items[s]}), 2));
  }
  return spec;
}

static void init_nfa(Nfa *nfa, AvText *regex, AvTracer *t) {
  *nfa = (Nfa){.regex = regex, .start = -1, .accept = -1};
  const char *source = av_text_str(regex);
  Parser parser = {source, 0};
  Tree *tree = alternation(&parser);
  Fragment whole = build(nfa, tree, source);
  nfa->accept = add_state(nfa, "ok", '\0', -1);
  patch(nfa, &whole.exits, nfa->accept);
  nfa->start = whole.start;

  place(nfa, tree, 0, 0);
  nfa->column.items[nfa->accept] = tree->width;
  nfa->row.items[nfa->accept] = tree->height / 2;
  nfa->graph = av_graph(t, "nfa", drawing(nfa, tree->width, tree->height), NULL);
  av_note(t, "A letter state reads its letter and moves on; an operator state moves on without reading");
  nfa->seen = AV_NEW(int, nfa->label.len);
  for (int s = 0; s < nfa->label.len; s++) nfa->seen[s] = -1;
}

// Add a state to the set being gathered. A split state is passed through at once, along both arrows.
static void reach(Nfa *nfa, int state, int step, AvInts *reached) {
  if (nfa->seen[state] == step) return;
  nfa->seen[state] = step;
  if (nfa->out1.items[state] >= 0) {  // only split states have a second arrow
    av_graph_inspect(nfa->graph, state, nfa->out.items[state]);
    reach(nfa, nfa->out.items[state], step, reached);
    av_graph_inspect(nfa->graph, state, nfa->out1.items[state]);
    reach(nfa, nfa->out1.items[state], step, reached);
    return;
  }
  av_push(reached, state);
  av_graph_mark_node(nfa->graph, state, "frontier");
}

// Does the expression match the whole text? Keeps the set of states the machine could be in.
static bool matches(Nfa *nfa, AvText *text, AvTracer *t) {
  AvInts current = {0};
  reach(nfa, nfa->start, 0, &current);
  for (int k = 0; k < current.len; k++) {
    av_graph_mark_node(nfa->graph, current.items[k], "active");
  }
  av_set(t, "active", av_int(current.len));
  for (int i = 0; i < av_text_size(text); i++) {
    av_text_pointer(text, "i", i);
    char letter = av_text_get(text, i);
    AvInts reached = {0};
    for (int k = 0; k < current.len; k++) {
      int state = current.items[k];
      if (nfa->reads.items[state] == letter) {
        av_graph_inspect(nfa->graph, state, nfa->out.items[state]);
        reach(nfa, nfa->out.items[state], i + 1, &reached);
      }
    }
    for (int k = 0; k < current.len; k++) {
      int state = current.items[k];
      if (nfa->seen[state] != i + 1) {
        av_graph_mark_node(nfa->graph, state, "idle");
      }
    }
    for (int k = 0; k < reached.len; k++) {
      av_graph_mark_node(nfa->graph, reached.items[k], "active");
    }
    current = reached;
    av_set(t, "active", av_int(current.len));
    if (current.len == 0) {
      av_note(t, "No state is left: no text that begins like this can match");
      return false;
    }
  }
  if (av_ints_contains(&current, nfa->accept)) {
    av_graph_mark_node(nfa->graph, nfa->accept, "done");
    av_note(t, "The text has been read and ok is among the states: it matches");
    return true;
  }
  av_note(t, "The text has been read and ok is not among the states: no match");
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *regex = av_text(t, "regex", av_get_str(input, "regex"));
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  av_text_align(text, regex, 0);  // one picture: the text under the expression
  Nfa nfa;
  init_nfa(&nfa, regex, t);
  matches(&nfa, text, t);
}

ALGOVIZ_TOPIC("strings/thompson-nfa", run);
