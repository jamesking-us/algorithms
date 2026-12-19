// Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values.
#include "algoviz/topic.h"

// How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it.
static int precedence(char symbol) {
  switch (symbol) {
    case '(': return 0;
    case '+': case '-': return 1;
    case '*': return 2;
    default: return 3;  // '^'
  }
}

static const char kRightAssociative = '^';  // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

// A linked stack of operators. Each node shows its operator and holds its precedence.
typedef struct {
  AvNodes *nodes;
  AvNode *top;
  AV_VEC(char) symbols;  // the operators from bottom to top, untraced
  AvInts positions;      // and where each stands in the expression
} OperatorStack;

// An operator taken off the stack: its symbol and where it stands in the expression.
typedef struct {
  char symbol;
  int position;
} Popped;

static bool stack_empty(const OperatorStack *s) { return s->top == NULL; }

static void push_operator(OperatorStack *s, char symbol, int position) {
  AvNode *node = av_nodes_create_label(s->nodes, precedence(symbol), av_format("%c", symbol));
  if (s->top != NULL) {
    av_node_set_next(node, s->top);
  }
  s->top = node;
  av_nodes_pointer(s->nodes, "top", node);
  av_push(&s->symbols, symbol);
  av_push(&s->positions, position);
}

// Take the top operator off: its symbol and where it stands in the expression.
static Popped pop_operator(OperatorStack *s) {
  AvNode *node = s->top;
  s->top = av_node_next(node);
  av_nodes_pointer(s->nodes, "top", s->top);
  av_nodes_free(s->nodes, node);
  Popped popped = {av_last(&s->symbols), av_last(&s->positions)};
  s->symbols.len--;
  s->positions.len--;
  return popped;
}

static int top_precedence(OperatorStack *s) { return av_node_value(s->top); }

static void pop_to_output(OperatorStack *operators, AvText *output, AvText *expression) {
  Popped popped = pop_operator(operators);
  av_text_append(output, av_format("%c", popped.symbol));
  av_text_mark(expression, popped.position, "done");
}

// Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.
//
// An operator waits until one that binds less tightly arrives, so everything popped before
// it binds at least as tightly and belongs in the output first.
static AvText *to_postfix(AvText *expression, AvTracer *t) {
  AvText *output = av_text(t, "output", "");
  av_text_align(output, expression, 0);
  OperatorStack operators = {0};
  operators.nodes = av_nodes(t, "operators", "list");

  for (int i = 0; i < av_text_size(expression); i++) {
    av_text_pointer(expression, "i", i);
    char token = av_text_get(expression, i);
    if (is_digit(token)) {
      av_text_append(output, av_format("%c", token));
      av_text_mark(expression, i, "done");
    } else if (token == '(') {
      push_operator(&operators, token, i);
      av_text_mark(expression, i, "frontier");
    } else if (token == ')') {
      while (top_precedence(&operators) != precedence('(')) {
        pop_to_output(&operators, output, expression);
      }
      int opening = pop_operator(&operators).position;  // parentheses never reach the output
      av_text_mark(expression, opening, "rejected");
      av_text_mark(expression, i, "rejected");
    } else {
      int mine = precedence(token);
      while (!stack_empty(&operators)) {
        int above = top_precedence(&operators);
        if (above < mine || (above == mine && token == kRightAssociative)) {
          break;
        }
        pop_to_output(&operators, output, expression);
      }
      push_operator(&operators, token, i);
      av_text_mark(expression, i, "frontier");
    }
  }
  av_text_pointer(expression, "i", -1);
  while (!stack_empty(&operators)) {
    pop_to_output(&operators, output, expression);
  }
  return output;
}

static int apply(char op, int a, int b) {
  if (op == '+') return a + b;
  if (op == '-') return a - b;
  if (op == '*') return a * b;
  int power = 1;  // '^': b is never negative
  for (int k = 0; k < b; k++) power *= a;
  return power;
}

// Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result.
static int evaluate(AvText *postfix, AvTracer *t) {
  AvStack *values = av_stack(t, "values", NULL);
  for (int i = 0; i < av_text_size(postfix); i++) {
    av_text_pointer(postfix, "i", i);
    char token = av_text_get(postfix, i);
    if (is_digit(token)) {
      av_stack_push(values, token - '0');
    } else {
      int b = av_stack_pop(values);  // the right operand is on top
      int a = av_stack_pop(values);
      av_stack_push(values, apply(token, a, b));
    }
  }
  av_text_pointer(postfix, "i", -1);
  return av_stack_pop(values);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "On the stack");
  av_legend(t, "done", "In the output");
  av_legend(t, "rejected", "Dropped");
  AvText *expression = av_text(t, "expression", av_get_str(input, "expression"));
  av_note(t, "Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^");
  AvText *postfix = to_postfix(expression, t);
  av_note(t, "The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values");
  int result = evaluate(postfix, t);
  av_set(t, "result", av_int(result));
}

ALGOVIZ_TOPIC("strings/shunting-yard", run);
