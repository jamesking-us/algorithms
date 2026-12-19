// Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
// power; the loop keeps extending the expression on its left while the next operator binds at
// least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
// machine, which runs it.
//
// Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
#include <ctype.h>

#include "algoviz/topic.h"

enum { LEFT = 0, RIGHT = 1 };  // the columns of the binding power table
static const char *const ROWS[] = {"+ -", "*", "^", "prefix -", "call ("};
enum { ADD = 0, MUL = 1, POW = 2, PREFIX = 3, CALL = 4 };
static const int POWERS[][2] = {{10, 11}, {20, 21}, {31, 30}, {0, 25}, {40, 0}};  // ^ binds right to left: its right power is lower

static bool same(const char *a, const char *b) { return strcmp(a, b) == 0; }

static const char *opcode(const char *op) {
  if (same(op, "+")) return "add";
  if (same(op, "-")) return "sub";
  if (same(op, "*")) return "mul";
  return "pow";
}

static bool is_number(const char *token) { return token[0] != '\0' && isdigit((unsigned char)token[0]); }
static bool is_name(const char *token) { return token[0] != '\0' && isalpha((unsigned char)token[0]); }

typedef struct {
  const char *text;
  int start;
  int end;  // inclusive
} Token;

typedef AV_VEC(Token) Tokens;

// The tokens of the source, each with where it starts and ends (inclusive).
static Tokens tokenize(const char *source) {
  Tokens tokens = {0};
  int size = (int)strlen(source);
  int i = 0;
  while (i < size) {
    int start = i;
    unsigned char ch = (unsigned char)source[i];
    if (ch == ' ') {
      i++;
      continue;
    }
    if (isdigit(ch)) {
      while (i < size && isdigit((unsigned char)source[i])) i++;
    } else if (isalpha(ch)) {
      while (i < size && isalpha((unsigned char)source[i])) i++;
    } else {
      i++;
    }
    av_push(&tokens, (Token){av_format("%.*s", i - start, source + start), start, i - 1});
  }
  return tokens;
}

// Parses the tokens into a tree of nodes, reading binding powers from the table.
typedef struct {
  AvText *text;
  AvGrid *powers;
  AvTracer *t;
  Tokens tokens;
  int next;
  AvNodes *tree;
  AvStrs kinds;   // what each node of the tree stands for, by node id
  AvStrs labels;  // and the text it shows
} Parser;

static const char *peek(const Parser *p) { return p->next < p->tokens.len ? p->tokens.items[p->next].text : ""; }

// Consume the next token and show it consumed.
static const char *take(Parser *p) {
  Token token = p->tokens.items[p->next];
  p->next++;
  av_text_range(p->text, "token", token.start, token.end);
  for (int i = token.start; i <= token.end; i++) av_text_mark(p->text, i, "done");
  return token.text;
}

static void expect(Parser *p, const char *token) {
  if (!same(peek(p), token)) av_fail("expected %s", token);
  take(p);
}

static AvNode *make_node(Parser *p, const char *kind, const char *label, int value, AvNode *const *children, int count) {
  AvNode *made = av_nodes_create_label(p->tree, value, label);
  av_push(&p->kinds, kind);
  av_push(&p->labels, label);
  if (count > 0) av_node_set_children(made, children, count);
  return made;
}

// Parse an expression whose operators all bind at least `min_power` tightly to their left.
static AvNode *expression(Parser *p, int min_power) {
  av_enter_with(p->t, "expression", {"min_power", av_int(min_power)});
  const char *token = take(p);
  // The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
  AvNode *left = NULL;
  if (is_number(token)) {
    left = make_node(p, "number", token, atoi(token), NULL, 0);
  } else if (is_name(token)) {
    left = make_node(p, "name", token, 0, NULL, 0);
  } else if (same(token, "-")) {
    int power = av_grid_get(p->powers, PREFIX, RIGHT);
    AvNode *negation = make_node(p, "neg", "neg", 0, NULL, 0);
    AvNode *operand = expression(p, power);
    av_node_set_children(negation, &operand, 1);
    left = negation;
  } else if (same(token, "(")) {
    left = expression(p, 0);
    expect(p, ")");
  } else {
    av_fail("unexpected %s", token);
  }
  // Operators that follow: each takes what is on its left if it binds tightly enough.
  while (same(peek(p), "+") || same(peek(p), "-") || same(peek(p), "*") || same(peek(p), "^") || same(peek(p), "(")) {
    const char *op = peek(p);
    int row = same(op, "(") ? CALL : (same(op, "+") || same(op, "-") ? ADD : (same(op, "*") ? MUL : POW));
    int power = av_grid_get(p->powers, row, LEFT);
    if (power < min_power) {
      // The operator waiting in the caller binds more tightly: it takes `left`.
      av_notef(p->t, "%s binds with %d < %d: return, and the operator before takes the operand", op, power, min_power);
      break;
    }
    take(p);
    if (same(op, "(")) {
      AvNode *call = make_node(p, "call", av_format("%s()", p->labels.items[av_node_id(left)]), 0, &left, 1);
      AV_VEC(AvNode *) arguments = {0};
      av_push(&arguments, left);
      if (!same(peek(p), ")")) {
        AvNode *argument = expression(p, 0);
        av_push(&arguments, argument);
        av_node_set_children(call, arguments.items, arguments.len);
        while (same(peek(p), ",")) {
          take(p);
          argument = expression(p, 0);
          av_push(&arguments, argument);
          av_node_set_children(call, arguments.items, arguments.len);
        }
      }
      expect(p, ")");
      left = call;
    } else {
      int right_power = av_grid_get(p->powers, row, RIGHT);
      AvNode *binary = make_node(p, "binary", op, 0, &left, 1);
      AvNode *right = expression(p, right_power);
      av_node_set_children(binary, ((AvNode *[]){left, right}), 2);
      left = binary;
    }
  }
  av_exit(p->t);
  return left;
}

static AvNode *parse(Parser *p) {
  AvNode *root = expression(p, 0);
  if (p->next < p->tokens.len) av_fail("unexpected %s after the expression", peek(p));
  av_text_range(p->text, "token", 1, 0);
  return root;
}

typedef struct {
  const char *op;
  int argument;
} Instruction;

typedef AV_VEC(Instruction) Program;

// Append an instruction: its operation and, for push and calls, its argument.
static void emit(AvGrid *code, Program *program, const char *op, int argument) {
  int row = av_grid_add_row(code, av_format("%d", program->len));
  av_grid_set_text(code, row, 0, op);
  if (same(op, "push") || same(op, "max") || same(op, "min") || same(op, "abs")) av_grid_set(code, row, 1, argument);
  av_push(program, (Instruction){op, argument});
}

// Post-order: the code of the operands, then the instruction that combines them.
static void compile_tree(AvNode *node, Parser *parser, AvGrid *code, Program *program) {
  const char *kind = parser->kinds.items[av_node_id(node)];
  int count = av_node_child_count(node);
  if (same(kind, "number")) {
    emit(code, program, "push", av_node_peek(node));
  } else if (same(kind, "neg")) {
    compile_tree(av_node_child_at(node, 0), parser, code, program);
    emit(code, program, "neg", 0);
  } else if (same(kind, "binary")) {
    compile_tree(av_node_child_at(node, 0), parser, code, program);
    compile_tree(av_node_child_at(node, 1), parser, code, program);
    emit(code, program, opcode(parser->labels.items[av_node_id(node)]), 0);
  } else if (same(kind, "call")) {
    for (int i = 1; i < count; i++) compile_tree(av_node_child_at(node, i), parser, code, program);
    AvNode *function = av_node_child_at(node, 0);
    av_node_mark(function, "path");  // the name of the function, compiled into the call instruction
    emit(code, program, parser->labels.items[av_node_id(function)], count - 1);
  } else {
    av_fail("%s is not called", parser->labels.items[av_node_id(node)]);
  }
  av_node_mark(node, "path");
}

static int power_of(int base, int exponent) {
  int result = 1;
  for (int k = 0; k < exponent; k++) result *= base;
  return result;
}

// Run the bytecode: every instruction takes its operands off the stack and pushes its result.
static int execute(AvGrid *code, const Program *program, AvTracer *t) {
  AvStack *stack = av_stack(t, "stack", NULL);
  for (int pc = 0; pc < program->len; pc++) {
    if (pc > 0) av_grid_mark(code, pc - 1, 0, "done");
    av_grid_mark(code, pc, 0, "active");
    Instruction instruction = program->items[pc];
    const char *op = instruction.op;
    if (same(op, "push")) {
      av_stack_push(stack, instruction.argument);
    } else if (same(op, "neg")) {
      int value = av_stack_pop(stack);
      av_stack_push(stack, -value);
    } else if (same(op, "max") || same(op, "min") || same(op, "abs")) {
      int best = av_stack_pop(stack);
      for (int k = 0; k < instruction.argument - 1; k++) {
        int value = av_stack_pop(stack);
        if ((same(op, "max") && value > best) || (same(op, "min") && value < best)) best = value;
      }
      if (same(op, "abs") && best < 0) best = -best;
      av_stack_push(stack, best);
    } else {
      int b = av_stack_pop(stack);  // the right operand is on top
      int a = av_stack_pop(stack);
      if (same(op, "add")) {
        av_stack_push(stack, a + b);
      } else if (same(op, "sub")) {
        av_stack_push(stack, a - b);
      } else if (same(op, "mul")) {
        av_stack_push(stack, a * b);
      } else {
        av_stack_push(stack, power_of(a, b));
      }
    }
  }
  av_grid_mark(code, program->len - 1, 0, "done");
  return av_stack_pop(stack);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Read");
  av_legend(t, "path", "Compiled");
  AvGrid *powers = av_table(t, "binding powers", ROWS, 5, ((const char *[]){"left", "right"}), 2);
  for (int row = 0; row < 5; row++) {
    int left = POWERS[row][0], right = POWERS[row][1];
    if (row == PREFIX) {
      av_grid_set_text(powers, row, LEFT, "-");
    } else {
      av_grid_set(powers, row, LEFT, left);
    }
    if (row == CALL) {
      av_grid_set_text(powers, row, RIGHT, "-");
    } else {
      av_grid_set(powers, row, RIGHT, right);
    }
  }
  AvText *text = av_text(t, "source", av_get_str(input, "expression"));
  Parser parser = {.text = text, .powers = powers, .t = t, .tokens = tokenize(av_text_str(text))};
  parser.tree = av_nodes(t, "tree", "tree");
  AvNode *root = parse(&parser);
  av_note(t, "Compile the tree in post-order: operands first, then the operation that uses them");
  static const char *const no_rows[1] = {NULL};
  AvGrid *code = av_table(t, "bytecode", no_rows, 0, ((const char *[]){"op", "arg"}), 2);
  Program program = {0};
  compile_tree(root, &parser, code, &program);
  int result = execute(code, &program, t);
  av_set(t, "result", av_int(result));
}

ALGOVIZ_TOPIC("strings/pratt-parsing", run);
