// Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression.
#include <setjmp.h>

#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeVec;

// Parses and evaluates expressions of single digits, +, -, * and parentheses.
//
//   expr   = term { ("+" | "-") term }
//   term   = factor { "*" factor }
//   factor = digit | "(" expr ")"
//
// Each rule is a function. A call of a function adds a node for its rule under the node of the
// rule that called it, so the tree grows as the calls go deeper.
typedef struct {
  AvText *text;
  AvTracer *t;
  AvNodes *tree;
  int pos;
  NodeVec pending;  // the nodes of the rules still running, innermost last
  jmp_buf error;    // where a syntax error goes: the input does not follow the grammar
} Parser;

static int expr(Parser *p, AvNode *parent);

// The next character, or 0 at the end of the input.
static char peek(Parser *p) { return p->pos < av_text_size(p->text) ? av_text_get(p->text, p->pos) : '\0'; }

// A new node, hung under `parent` after its other children.
static AvNode *add(Parser *p, AvNode *parent, const char *label) {
  AvNode *node = av_nodes_create_label(p->tree, 0, label);
  if (parent != NULL) {
    int count = av_node_child_count(parent);
    AvNode **children = AV_NEW(AvNode *, count + 1);
    for (int k = 0; k < count; k++) children[k] = av_node_child_at(parent, k);
    children[count] = node;
    av_node_set_children(parent, children, count + 1);
  }
  return node;
}

static AvNode *open_rule(Parser *p, const char *rule, AvNode *parent) {
  av_enter_with(p->t, rule, {"pos", av_int(p->pos)});
  AvNode *node = add(p, parent, rule);
  av_node_mark(node, "active");
  av_push(&p->pending, node);
  return node;
}

static void close_rule(Parser *p, AvNode *node, int value) {
  av_node_note(node, av_format("=%d", value));
  av_node_mark(node, "done");
  p->pending.len--;
  av_exit(p->t);
}

// Consume the next character, which the caller has checked, as a leaf of the tree.
static char take(Parser *p, AvNode *parent) {
  char symbol = av_text_peek(p->text, p->pos);
  AvNode *leaf = add(p, parent, av_format("%c", symbol));
  av_node_mark(leaf, "done");
  av_text_mark(p->text, p->pos, "done");
  p->pos++;
  av_text_pointer(p->text, "pos", p->pos);
  return symbol;
}

static _Noreturn void fail(Parser *p, const char *expected) {
  if (p->pos < av_text_size(p->text)) {
    av_text_mark(p->text, p->pos, "rejected");
  }
  av_notef(p->t, "Syntax error at position %d: expected %s", p->pos, expected);
  longjmp(p->error, 1);
}

static int term(Parser *p, AvNode *parent);
static int factor(Parser *p, AvNode *parent);

static int expr(Parser *p, AvNode *parent) {
  AvNode *node = open_rule(p, "expr", parent);
  int value = term(p, node);
  for (char ahead = peek(p); ahead == '+' || ahead == '-'; ahead = peek(p)) {
    char op = take(p, node);
    int right = term(p, node);
    value = op == '+' ? value + right : value - right;
  }
  close_rule(p, node, value);
  return value;
}

static int term(Parser *p, AvNode *parent) {
  AvNode *node = open_rule(p, "term", parent);
  int value = factor(p, node);
  while (peek(p) == '*') {
    take(p, node);
    value *= factor(p, node);
  }
  close_rule(p, node, value);
  return value;
}

static int factor(Parser *p, AvNode *parent) {
  AvNode *node = open_rule(p, "factor", parent);
  char ahead = peek(p);
  int value;
  if (ahead == '(') {
    take(p, node);
    value = expr(p, node);
    if (peek(p) != ')') {
      fail(p, ")");
    }
    take(p, node);
  } else if (ahead >= '0' && ahead <= '9') {
    value = take(p, node) - '0';
  } else {
    fail(p, "a digit or (");
  }
  close_rule(p, node, value);
  return value;
}

// The value of the whole input. Jumps to p->error if it is not an expression.
static int parse(Parser *p) {
  av_text_pointer(p->text, "pos", 0);
  int value = expr(p, NULL);
  if (p->pos < av_text_size(p->text)) {
    fail(p, "an operator or the end");
  }
  return value;
}

// After an error, the rules still running fail too, innermost first.
static void abandon(Parser *p) {
  while (p->pending.len > 0) {
    av_node_mark(av_last(&p->pending), "rejected");
    p->pending.len--;
    av_exit(p->t);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Being parsed");
  av_legend(t, "done", "Parsed");
  av_legend(t, "rejected", "Failed");
  AvText *text = av_text(t, "input", av_get_str(input, "expression"));
  Parser *parser = AV_NEW(Parser, 1);
  parser->text = text;
  parser->t = t;
  parser->tree = av_nodes(t, "parse tree", "tree");
  if (setjmp(parser->error) != 0) {
    abandon(parser);
    return;
  }
  int value = parse(parser);
  av_set(t, "value", av_int(value));
}

ALGOVIZ_TOPIC("strings/recursive-descent-parsing", run);
