// Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
// carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
// condition of a path that reaches a failure to get an input that triggers it.
#include <stdint.h>
#include <stdlib.h>

#include "algoviz/topic.h"

static const char *negated(const char *comparison) {
  if (strcmp(comparison, "<") == 0) {
    return ">=";
  }
  if (strcmp(comparison, ">=") == 0) {
    return "<";
  }
  if (strcmp(comparison, ">") == 0) {
    return "<=";
  }
  if (strcmp(comparison, "<=") == 0) {
    return ">";
  }
  if (strcmp(comparison, "==") == 0) {
    return "!=";
  }
  if (strcmp(comparison, "!=") == 0) {
    return "==";
  }
  av_fail("unknown comparison %s", comparison);
}

static bool holds(int64_t left, const char *comparison, int64_t right) {
  if (strcmp(comparison, "<") == 0) {
    return left < right;
  }
  if (strcmp(comparison, "<=") == 0) {
    return left <= right;
  }
  if (strcmp(comparison, ">") == 0) {
    return left > right;
  }
  if (strcmp(comparison, ">=") == 0) {
    return left >= right;
  }
  if (strcmp(comparison, "==") == 0) {
    return left == right;
  }
  if (strcmp(comparison, "!=") == 0) {
    return left != right;
  }
  av_fail("unknown comparison %s", comparison);
}

static const char *spaced(const AvJson *tokens) {
  const char *text = "";
  for (int k = 0; k < av_len(tokens); k++) {
    text = av_format("%s%s%s", text, text[0] == '\0' ? "" : " ", av_at_str(tokens, k));
  }
  return text;
}

static AvStrs strings(const AvJson *items) {
  AvStrs out = {0};
  for (int k = 0; k < av_len(items); k++) {
    av_push(&out, av_at_str(items, k));
  }
  return out;
}

// One statement of the function, and the row of the table of code it is shown in.
//
// `kind` is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
// "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition is
// `operand comparison operand`.
typedef struct Statement Statement;
typedef AV_VEC(Statement) Statements;
struct Statement {
  const char *kind;
  int row;
  const char *target;
  AvStrs tokens;
  Statements then;
  Statements otherwise;
};

// Turn the statements of the input into Statement objects, adding a line of code for each. A line
// starts with one dot for each block it is nested in.
static Statements parse(const AvJson *source, int depth, AvStrs *labels) {
  const char *indent = "";
  for (int d = 0; d < depth; d++) {
    indent = av_format("%s· ", indent);
  }
  Statements out = {0};
  for (int k = 0; k < av_len(source); k++) {
    const AvJson *item = av_at(source, k);
    Statement statement = {0};
    statement.row = labels->len;
    statement.target = "";
    if (av_has(item, "def")) {
      statement.kind = "def";
      statement.target = av_get_str(item, "def");
      statement.tokens = strings(av_get(item, "expr"));
      av_push(labels, av_format("%s%s = %s", indent, statement.target, spaced(av_get(item, "expr"))));
    } else if (av_has(item, "if")) {
      statement.kind = "if";
      statement.tokens = strings(av_get(item, "if"));
      av_push(labels, av_format("%sif %s:", indent, spaced(av_get(item, "if"))));
      statement.then = parse(av_get(item, "then"), depth + 1, labels);
      if (av_has(item, "else") && av_len(av_get(item, "else")) > 0) {
        av_push(labels, av_format("%selse:", indent));
        statement.otherwise = parse(av_get(item, "else"), depth + 1, labels);
      }
    } else if (av_has(item, "while")) {
      statement.kind = "while";
      statement.tokens = strings(av_get(item, "while"));
      av_push(labels, av_format("%swhile %s:", indent, spaced(av_get(item, "while"))));
      statement.then = parse(av_get(item, "do"), depth + 1, labels);
    } else {
      statement.kind = "fail";
      av_push(labels, av_format("%sfail()", indent));
    }
    av_push(&out, statement);
  }
  return out;
}

// A symbolic value: the coefficient of each input, then a constant. With inputs x and y, {2, -1, 3}
// is 2*x - y + 3 and {0, 0, 7} is the number 7. An array of (number of inputs + 1) ints.
typedef int *Linear;
typedef AV_VEC(Linear) Linears;

// `left comparison right`, where each side is a linear expression over the inputs.
typedef struct {
  Linear left;
  const char *comparison;
  Linear right;
} Constraint;
typedef AV_VEC(Constraint) Constraints;

// What the solver found: the first point that satisfies the constraints, if any, and how many do.
typedef struct {
  bool found;
  int *point;
  int count;
} Solution;

// The statements still to do on a path: a stack of (statements, index of the next one).
typedef struct {
  const Statements *statements;
  int next;
} WorkItem;
typedef AV_VEC(WorkItem) Work;

// The function, its inputs, and what the exploration has found so far.
typedef struct {
  AvTracer *t;
  AvStrs inputs;
  int lo;
  int hi;
  int unroll;
  Statements body;
  int *executed;
  AvGrid *code;
  AvNodes *tree;
  AvSymbolStack *condition;
  Constraints constraints;
  AvStrs names;  // the variables assigned so far on this path, and their values
  Linears values;
  int paths;
  int solver_calls;
  int failures;   // the number of paths that reach fail()
  AvStrs outcomes;  // how each path ended
} Explorer;

static int width(const Explorer *e) { return e->inputs.len + 1; }

static AvGrid *make_table(Explorer *e, const AvJson *input, AvTracer *t) {
  if (e->inputs.len == 0 || e->inputs.len > 2) {
    av_fail("one or two inputs");
  }
  const char *header = "";
  for (int k = 0; k < e->inputs.len; k++) {
    header = av_format("%s%s%s", header, header[0] == '\0' ? "" : ", ", e->inputs.items[k]);
  }
  AvStrs labels = {0};
  av_push(&labels, av_format("f(%s):", header));
  e->body = parse(av_get(input, "body"), 0, &labels);
  e->executed = AV_NEW(int, labels.len + 1);
  const char *columns[] = {"runs"};
  return av_table(t, "code", labels.items, labels.len, columns, 1);
}

static void new_explorer(Explorer *e, const AvJson *input, AvTracer *t) {
  *e = (Explorer){0};
  e->t = t;
  e->inputs = strings(av_get(input, "inputs"));
  e->lo = (int)av_at_int(av_get(input, "domain"), 0);
  e->hi = (int)av_at_int(av_get(input, "domain"), 1);
  e->unroll = (int)av_get_int(input, "unroll");
  e->code = make_table(e, input, t);
  e->tree = av_nodes(t, "paths", "tree");
  e->condition = av_symbol_stack(t, "path condition");
}

// -- symbolic values -----------------------------------------------------------

static Linear constant(const Explorer *e, int value) {
  Linear out = AV_NEW(int, width(e));
  out[e->inputs.len] = value;
  return out;
}

static Linear copy_linear(const Explorer *e, const int *value) {
  Linear out = AV_NEW(int, width(e));
  memcpy(out, value, sizeof(int) * (size_t)width(e));
  return out;
}

static bool is_constant(const Explorer *e, const int *value) {
  for (int k = 0; k < e->inputs.len; k++) {
    if (value[k] != 0) {
      return false;
    }
  }
  return true;
}

static Linear operand(const Explorer *e, const char *token) {
  const int input = av_strs_index(&e->inputs, token);
  if (input >= 0) {
    Linear value = constant(e, 0);
    value[input] = 1;
    return value;
  }
  const int name = av_strs_index(&e->names, token);
  if (name >= 0) {
    return copy_linear(e, e->values.items[name]);
  }
  if (token[0] >= 'a' && token[0] <= 'z') {
    av_fail("%s is read before it is written", token);
  }
  return constant(e, atoi(token));
}

// The symbolic value of `operand` or `operand op operand`.
static Linear evaluate(const Explorer *e, const AvStrs *tokens) {
  Linear left = operand(e, tokens->items[0]);
  if (tokens->len == 1) {
    return left;
  }
  const Linear right = operand(e, tokens->items[2]);
  const char *op = tokens->items[1];
  if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0) {
    const int sign = strcmp(op, "+") == 0 ? 1 : -1;
    for (int k = 0; k < width(e); k++) {
      left[k] += sign * right[k];
    }
    return left;
  }
  if (strcmp(op, "*") == 0) {
    if (!is_constant(e, left) && !is_constant(e, right)) {
      av_fail("a product of two unknowns is not linear");
    }
    const int factor = is_constant(e, left) ? left[e->inputs.len] : right[e->inputs.len];
    Linear scaled = copy_linear(e, is_constant(e, left) ? right : left);
    for (int k = 0; k < width(e); k++) {
      scaled[k] *= factor;
    }
    return scaled;
  }
  av_fail("unknown operator %s", op);
}

static Linear evaluate_token(const Explorer *e, const char *token) {
  AvStrs tokens = {0};
  av_push(&tokens, token);
  return evaluate(e, &tokens);
}

// A linear expression as text, such as `x + 3` or `2*x - y`.
static const char *text(const Explorer *e, const int *value) {
  const char *out = "";
  for (int k = 0; k < e->inputs.len; k++) {
    const int c = value[k];
    if (c == 0) {
      continue;
    }
    const char *term = abs(c) == 1 ? e->inputs.items[k] : av_format("%d*%s", abs(c), e->inputs.items[k]);
    if (out[0] == '\0') {
      out = c > 0 ? term : av_format("-%s", term);
    } else {
      out = av_format("%s%s%s", out, c > 0 ? " + " : " - ", term);
    }
  }
  const int c = value[e->inputs.len];
  if (out[0] == '\0') {
    return av_format("%d", c);
  }
  if (c > 0) {
    out = av_format("%s + %d", out, c);
  } else if (c < 0) {
    out = av_format("%s - %d", out, -c);
  }
  return out;
}

static const char *describe(const Explorer *e, const Constraint *constraint) {
  return av_format("%s %s %s", text(e, constraint->left), constraint->comparison, text(e, constraint->right));
}

// -- the solver ----------------------------------------------------------------

static bool satisfied(const Explorer *e, const int *point) {
  for (int j = 0; j < e->constraints.len; j++) {
    const Constraint *constraint = &e->constraints.items[j];
    int64_t left = constraint->left[e->inputs.len];
    int64_t right = constraint->right[e->inputs.len];
    for (int k = 0; k < e->inputs.len; k++) {
      left += (int64_t)constraint->left[k] * point[k];
      right += (int64_t)constraint->right[k] * point[k];
    }
    if (!holds(left, constraint->comparison, right)) {
      return false;
    }
  }
  return true;
}

// Try every combination of input values in the domain, smallest first. Returns the first one that
// satisfies the whole path condition (if any) and, if `count_all`, how many do.
static Solution solve(Explorer *e, bool count_all) {
  e->solver_calls++;
  Solution solution = {false, NULL, 0};
  const int n = e->inputs.len;
  int *point = AV_NEW(int, n);
  for (int k = 0; k < n; k++) {
    point[k] = e->lo;
  }
  for (;;) {
    if (satisfied(e, point)) {
      solution.count++;
      if (!solution.found) {
        solution.found = true;
        solution.point = AV_NEW(int, n);
        memcpy(solution.point, point, sizeof(int) * (size_t)n);
      }
      if (!count_all) {
        break;
      }
    }
    int k = n - 1;
    while (k >= 0 && point[k] == e->hi) {
      point[k] = e->lo;
      k--;
    }
    if (k < 0) {
      break;
    }
    point[k]++;
  }
  return solution;
}

// -- exploration ---------------------------------------------------------------

// A path has ended at this node of the tree.
static void finish(Explorer *e, AvNode *node, const char *outcome, const char *state) {
  e->paths++;
  av_set(e->t, "paths", av_int(e->paths));
  av_push(&e->outcomes, outcome);
  av_node_note(node, outcome);
  av_node_mark(node, state);
}

// Back out of the branch taken last.
static void leave(Explorer *e) {
  e->constraints.len--;
  av_symbol_stack_pop(e->condition);
}

// Add a constraint to the path condition and a child to the tree. If nothing in the domain
// satisfies the condition any more, the path is dropped and NULL is returned.
static AvNode *branch(Explorer *e, AvNode *node, const char *field, const char *label, Constraint constraint) {
  AvNode *child = av_nodes_create_label(e->tree, 0, label);
  av_node_set_child(node, field, child);
  av_push(&e->constraints, constraint);
  av_symbol_stack_push(e->condition, describe(e, &constraint));
  const Solution solution = solve(e, false);
  av_set(e->t, "solver calls", av_int(e->solver_calls));
  if (!solution.found) {
    av_node_note(child, "unsat");
    av_node_mark(child, "rejected");
    leave(e);
    return NULL;
  }
  return child;
}

static Work copy_work(const WorkItem *items, int n) {
  Work out = {0};
  for (int k = 0; k < n; k++) {
    av_push(&out, items[k]);
  }
  return out;
}

// Run the statements still to do on this path. `unrolled` counts the loop iterations taken so far
// on this path.
static void explore(Explorer *e, const Work *start, AvNode *node, int unrolled) {
  Work work = copy_work(start->items, start->len);
  while (work.len > 0) {
    const Statements *statements = av_last(&work).statements;
    const int k = av_last(&work).next;
    if (k == statements->len) {
      work.len--;
      continue;
    }
    av_last(&work).next = k + 1;
    const Statement *statement = &statements->items[k];
    e->executed[statement->row]++;
    av_grid_set(e->code, statement->row, 0, e->executed[statement->row]);
    if (strcmp(statement->kind, "def") == 0) {
      const Linear value = evaluate(e, &statement->tokens);
      const int known = av_strs_index(&e->names, statement->target);
      if (known >= 0) {
        e->values.items[known] = value;
      } else {
        av_push(&e->names, statement->target);
        av_push(&e->values, value);
      }
      av_set(e->t, statement->target, av_str(text(e, value)));
      continue;
    }
    if (strcmp(statement->kind, "fail") == 0) {
      const Solution solution = solve(e, true);
      av_set(e->t, "solver calls", av_int(e->solver_calls));
      e->failures++;
      finish(e, node, "BUG", "target");
      int total = 1;
      const char *found = "";
      for (int i = 0; i < e->inputs.len; i++) {
        total *= e->hi - e->lo + 1;
        found = av_format("%s%s%s = %d", found, found[0] == '\0' ? "" : ", ", e->inputs.items[i], solution.point[i]);
      }
      av_notef(e->t, "fail() is reached. Solving the path condition gives %s; %d of the %d possible inputs take this path",
               found, solution.count, total);
      return;
    }
    const Linear left = evaluate_token(e, statement->tokens.items[0]);
    const Linear right = evaluate_token(e, statement->tokens.items[2]);
    const char *comparison = statement->tokens.items[1];
    const bool loop = strcmp(statement->kind, "while") == 0;
    if (is_constant(e, left) && is_constant(e, right)) {
      // Nothing unknown in the condition: only one way to go, and no fork.
      if (holds(left[e->inputs.len], comparison, right[e->inputs.len])) {
        if (loop) {
          if (unrolled == e->unroll) {
            finish(e, node, "cut", "frontier");
            return;
          }
          unrolled++;
          av_last(&work).next = k;  // after the body, test the condition again
        }
        av_push(&work, (WorkItem){&statement->then, 0});
      } else if (!loop) {
        av_push(&work, (WorkItem){&statement->otherwise, 0});
      }
      continue;
    }
    AvStrs names = {0};
    Linears values = {0};
    for (int i = 0; i < e->names.len; i++) {
      av_push(&names, e->names.items[i]);
      av_push(&values, e->values.items[i]);
    }
    Work below = copy_work(work.items, work.len - 1);
    AvNode *child = branch(e, node, "0",
                           av_format("%s%s%s", statement->tokens.items[0], comparison, statement->tokens.items[2]),
                           (Constraint){left, comparison, right});
    if (child != NULL) {
      if (loop && unrolled == e->unroll) {
        finish(e, child, "cut", "frontier");
      } else {
        Work taken = copy_work(below.items, below.len);
        av_push(&taken, (WorkItem){statements, loop ? k : k + 1});
        av_push(&taken, (WorkItem){&statement->then, 0});
        explore(e, &taken, child, loop ? unrolled + 1 : unrolled);
      }
      leave(e);
    }
    for (int i = 0; i < e->names.len; i++) {  // the other branch starts from the values at the fork
      if (i >= names.len) {
        av_set(e->t, e->names.items[i], av_null());
      } else if (memcmp(e->values.items[i], values.items[i], sizeof(int) * (size_t)width(e)) != 0) {
        av_set(e->t, names.items[i], av_str(text(e, values.items[i])));
      }
    }
    e->names = names;
    e->values = values;
    const char *other = negated(comparison);
    child = branch(e, node, "1", av_format("%s%s%s", statement->tokens.items[0], other, statement->tokens.items[2]),
                   (Constraint){left, other, right});
    if (child != NULL) {
      av_push(&below, (WorkItem){statements, k + 1});
      av_push(&below, (WorkItem){&statement->otherwise, 0});
      explore(e, &below, child, unrolled);
      leave(e);
    }
    return;
  }
  finish(e, node, "ok", "done");
}

static void explore_all(Explorer *e) {
  AvNode *root = av_nodes_create_label(e->tree, 0, "start");
  Work work = {0};
  av_push(&work, (WorkItem){&e->body, 0});
  explore(e, &work, root, 0);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Ends normally");
  av_legend(t, "target", "Reaches fail()");
  av_legend(t, "rejected", "No input takes this path");
  av_legend(t, "frontier", "Cut off: loop limit reached");
  Explorer *explorer = AV_NEW(Explorer, 1);
  new_explorer(explorer, input, t);
  explore_all(explorer);
  int cut = 0;
  for (int k = 0; k < explorer->outcomes.len; k++) {
    if (strcmp(explorer->outcomes.items[k], "cut") == 0) {
      cut++;
    }
  }
  const char *summary = av_format("%d paths explored with %d solver calls; %d reach fail()", explorer->paths,
                                  explorer->solver_calls, explorer->failures);
  if (cut > 0) {
    summary = av_format("%s; %d cut off after %d loop iterations, so longer runs were not examined", summary, cut,
                        explorer->unroll);
  }
  av_note(t, summary);
}

ALGOVIZ_TOPIC("developer-tools/symbolic-execution", run);
