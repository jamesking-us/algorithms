// Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
// calls without running the program, and report every path by which it reaches a call that acts. One
// real run of the program then shows which of the reported flows actually happen.
#include <stdlib.h>

#include "algoviz/topic.h"

// A variable (its column in the table), a number, or a piece of text.
typedef struct {
  int variable;     // -1 for a literal
  bool has_number;  // false for a variable or for text
  int number;
} Operand;
typedef AV_VEC(Operand) Operands;

// One statement and its row in the table of code.
//
// `kind` is "def" (target = operand, or target = operand + operand), "call" (a call, with or without
// a target) or "if" (`operand comparison operand`, then, otherwise).
typedef struct Statement Statement;
typedef AV_VEC(Statement) Statements;
struct Statement {
  const char *kind;
  int row;
  int target;
  const char *callee;
  Operands operands;
  const char *comparison;
  Statements then;
  Statements otherwise;
};

// A helper function: parameters, body and the variable it returns.
typedef struct {
  const char *name;
  AvInts params;
  AvInts locals;
  Statements body;
  int result;
  int header_row;
  int return_row;
} Function;
typedef AV_VEC(Function) Functions;

static AvStrs strings(const AvJson *items) {
  AvStrs out = {0};
  for (int k = 0; k < av_len(items); k++) {
    av_push(&out, av_at_str(items, k));
  }
  return out;
}

static const char *joined(const AvStrs *parts, const char *separator) {
  const char *text = "";
  for (int k = 0; k < parts->len; k++) {
    text = av_format("%s%s%s", text, k == 0 ? "" : separator, parts->items[k]);
  }
  return text;
}

// A main body and helper functions, turned into statements, lines of code and variables.
typedef struct {
  AvStrs sources;
  AvStrs sanitisers;
  AvStrs sinks;
  AvStrs labels;       // the lines of code
  AvStrs variables;    // the columns: every variable of the main body, then of each function
  AvInts scope;        // which function each variable belongs to, -1 for the main body
  AvInts source_rows;  // the lines that call a source; taint label k comes from source_rows[k]
  Functions functions;
  Statements body;
} Program;

// The column of a variable, adding one the first time the name is met in its scope.
static int variable(Program *p, const char *name, int in_scope) {
  for (int v = 0; v < p->variables.len; v++) {
    if (strcmp(p->variables.items[v], name) == 0 && p->scope.items[v] == in_scope) {
      return v;
    }
  }
  av_push(&p->variables, name);
  av_push(&p->scope, in_scope);
  return p->variables.len - 1;
}

static Operand operand(Program *p, const char *token, int in_scope) {
  if (token[0] >= 'a' && token[0] <= 'z') {
    return (Operand){variable(p, token, in_scope), false, 0};
  }
  if (token[0] == '-' || (token[0] >= '0' && token[0] <= '9')) {
    return (Operand){-1, true, atoi(token)};
  }
  return (Operand){-1, false, 0};
}

static Statements parse(Program *p, const AvJson *source, int in_scope, int depth) {
  const char *indent = av_format("%*s", 2 * depth, "");
  Statements out = {0};
  for (int i = 0; i < av_len(source); i++) {
    const AvJson *item = av_at(source, i);
    Statement statement = {0};
    statement.target = -1;
    statement.callee = "";
    statement.comparison = "";
    statement.row = p->labels.len;
    if (av_has(item, "if")) {
      statement.kind = "if";
      const AvStrs condition = strings(av_get(item, "if"));
      const Operand left = operand(p, condition.items[0], in_scope);
      av_push(&statement.operands, left);
      const Operand right = operand(p, condition.items[2], in_scope);
      av_push(&statement.operands, right);
      statement.comparison = condition.items[1];
      av_push(&p->labels, av_format("%sif %s:", indent, joined(&condition, " ")));
      statement.then = parse(p, av_get(item, "then"), in_scope, depth + 1);
      if (av_has(item, "else") && av_len(av_get(item, "else")) > 0) {
        av_push(&p->labels, av_format("%selse:", indent));
        statement.otherwise = parse(p, av_get(item, "else"), in_scope, depth + 1);
      }
    } else if (av_has(item, "call")) {
      statement.kind = "call";
      statement.callee = av_get_str(item, "call");
      const AvStrs arguments = strings(av_get(item, "args"));
      for (int k = 0; k < arguments.len; k++) {
        const Operand argument = operand(p, arguments.items[k], in_scope);
        av_push(&statement.operands, argument);
      }
      const char *text = av_format("%s(%s)", statement.callee, joined(&arguments, ", "));
      if (av_has(item, "def")) {
        text = av_format("%s = %s", av_get_str(item, "def"), text);
      }
      if (av_strs_contains(&p->sources, statement.callee)) {
        av_push(&p->source_rows, statement.row);
      }
      av_push(&p->labels, av_format("%s%s", indent, text));
      if (av_has(item, "def")) {
        statement.target = variable(p, av_get_str(item, "def"), in_scope);
      }
    } else {
      statement.kind = "def";
      const AvStrs tokens = strings(av_get(item, "expr"));
      for (int k = 0; k < tokens.len; k += 2) {
        const Operand term = operand(p, tokens.items[k], in_scope);
        av_push(&statement.operands, term);
      }
      av_push(&p->labels, av_format("%s%s = %s", indent, av_get_str(item, "def"), joined(&tokens, " ")));
      statement.target = variable(p, av_get_str(item, "def"), in_scope);
    }
    av_push(&out, statement);
  }
  return out;
}

static void new_program(Program *p, const AvJson *input) {
  *p = (Program){0};
  p->sources = strings(av_get(input, "sources"));
  p->sanitisers = strings(av_get(input, "sanitisers"));
  p->sinks = strings(av_get(input, "sinks"));
  const bool helpers = av_has(input, "functions");
  if (helpers) {
    const AvJson *specs = av_get(input, "functions");
    for (int k = 0; k < av_len(specs); k++) {
      Function function = {0};
      function.name = av_get_str(av_at(specs, k), "name");
      function.result = -1;
      function.header_row = -1;
      function.return_row = -1;
      av_push(&p->functions, function);
    }
  }
  p->body = parse(p, av_get(input, "body"), -1, 0);
  for (int k = 0; k < p->functions.len; k++) {
    const AvJson *spec = av_at(av_get(input, "functions"), k);
    Function *function = &p->functions.items[k];
    function->header_row = p->labels.len;
    const AvStrs params = strings(av_get(spec, "params"));
    av_push(&p->labels, av_format("def %s(%s):", function->name, joined(&params, ", ")));
    for (int j = 0; j < params.len; j++) {
      const int v = variable(p, params.items[j], k);
      av_push(&function->params, v);
    }
    function->body = parse(p, av_get(spec, "body"), k, 1);
    function->result = variable(p, av_get_str(spec, "result"), k);
    function->return_row = p->labels.len;
    av_push(&p->labels, av_format("  return %s", av_get_str(spec, "result")));
    for (int v = 0; v < p->variables.len; v++) {
      if (p->scope.items[v] == k) {
        av_push(&function->locals, v);
      }
    }
  }
  for (int row = 0; row < p->labels.len; row++) {
    p->labels.items[row] = av_format("%d: %s", row + 1, p->labels.items[row]);
  }
}

static const Function *find_function(const Program *p, const char *name) {
  for (int k = 0; k < p->functions.len; k++) {
    if (strcmp(p->functions.items[k].name, name) == 0) {
      return &p->functions.items[k];
    }
  }
  return NULL;
}

// The number of the taint label that the source called on a line gives out.
static int label_of(const Program *p, int row) {
  int k = 0;
  while (k < p->source_rows.len && p->source_rows.items[k] != row) {
    k++;
  }
  return k;
}

typedef struct {
  int label;
  int row;
} Flow;
typedef AV_VEC(Flow) Flows;

static bool has_flow(const Flows *flows, Flow flow) {
  for (int k = 0; k < flows->len; k++) {
    if (flows->items[k].label == flow.label && flows->items[k].row == flow.row) {
      return true;
    }
  }
  return false;
}

// Follow taint through the program text. Both arms of every `if` are followed, and what either
// leaves tainted stays tainted after it.
//
// state[v][k] says how taint label k reached variable v: the number of the last step of its route, or
// -1 if it has not. A step is a cell of the table, and the step before it.
typedef struct {
  const Program *program;
  AvGrid *table;
  AvGrid *flows;
  AvTracer *t;
  int count;
  int nvars;
  AvInts step_row;
  AvInts step_column;
  AvInts step_before;
  int *state;  // [v * count + k]
  AvStrs calling;
  Flows found;  // the flows reported: (label, row of the sink)
} StaticAnalysis;

static int *state_of(StaticAnalysis *a, int v) { return &a->state[v * a->count]; }

static int *copy_states(const StaticAnalysis *a) {
  int *out = AV_NEW(int, a->nvars * a->count + 1);
  memcpy(out, a->state, sizeof(int) * (size_t)(a->nvars * a->count));
  return out;
}

static void new_static(StaticAnalysis *a, const Program *program, AvGrid *table, AvGrid *flows, AvTracer *t) {
  *a = (StaticAnalysis){0};
  a->program = program;
  a->table = table;
  a->flows = flows;
  a->t = t;
  a->count = program->source_rows.len;
  a->nvars = program->variables.len;
  a->state = AV_NEW(int, a->nvars * a->count + 1);
  for (int k = 0; k < a->nvars * a->count; k++) {
    a->state[k] = -1;
  }
}

static int step(StaticAnalysis *a, int row, int column, int before) {
  av_push(&a->step_row, row);
  av_push(&a->step_column, column);
  av_push(&a->step_before, before);
  return a->step_row.len - 1;
}

// Write which sources taint variable v into its cell on a line.
static void show(StaticAnalysis *a, int row, int v) {
  const char *numbers = "";
  for (int k = 0; k < a->count; k++) {
    if (state_of(a, v)[k] != -1) {
      numbers = av_format("%s%s%d", numbers, numbers[0] == '\0' ? "" : ",", k + 1);
    }
  }
  if (numbers[0] != '\0') {
    av_grid_set_text(a->table, row, v, av_format("S%s", numbers));
    av_grid_mark(a->table, row, v, "target");
  } else {
    av_grid_set_text(a->table, row, v, "ok");
    av_grid_mark(a->table, row, v, "done");
  }
}

// The target carries every label that some operand carries.
static void assign(StaticAnalysis *a, int row, int target, const Operand *operands, int n) {
  int *merged = AV_NEW(int, a->count + 1);
  for (int k = 0; k < a->count; k++) {
    merged[k] = -1;
  }
  for (int j = 0; j < n; j++) {
    const Operand *op = &operands[j];
    if (op->variable != -1) {
      for (int k = 0; k < a->count; k++) {
        if (merged[k] == -1 && state_of(a, op->variable)[k] != -1) {
          merged[k] = step(a, row, target, state_of(a, op->variable)[k]);
        }
      }
    }
  }
  memcpy(state_of(a, target), merged, sizeof(int) * (size_t)a->count);
  show(a, row, target);
}

// A sink is called: each label on an argument is a flow from its source to here.
static void report(StaticAnalysis *a, const Statement *statement) {
  for (int j = 0; j < statement->operands.len; j++) {
    const Operand *op = &statement->operands.items[j];
    if (op->variable == -1) {
      continue;
    }
    show(a, statement->row, op->variable);
    for (int k = 0; k < a->count; k++) {
      int last = state_of(a, op->variable)[k];
      const Flow flow = {k, statement->row};
      if (last == -1 || has_flow(&a->found, flow)) {
        continue;
      }
      av_push(&a->found, flow);
      AvInts rows = {0};
      while (last != -1) {
        av_grid_mark(a->table, a->step_row.items[last], a->step_column.items[last], "path");
        av_push(&rows, a->step_row.items[last]);
        last = a->step_before.items[last];
      }
      const char *route = "";
      for (int r = rows.len - 1; r >= 0; r--) {
        route = av_format("%s%d > ", route, rows.items[r] + 1);
      }
      route = av_format("%s%d", route, statement->row + 1);
      const int row = av_grid_add_row(a->flows, av_format("S%d to %s(): lines %s", k + 1, statement->callee, route));
      av_grid_set(a->flows, row, 0, rows.len);
      av_notef(a->t, "Flow: what the source on line %d returned can reach %s() on line %d",
               a->program->source_rows.items[k] + 1, statement->callee, statement->row + 1);
    }
  }
}

static void static_block(StaticAnalysis *a, const Statements *statements);

static void static_call(StaticAnalysis *a, const Statement *statement) {
  const int row = statement->row;
  const Program *program = a->program;
  if (av_strs_contains(&program->sources, statement->callee)) {
    if (statement->target != -1) {
      const int k = label_of(program, row);
      for (int j = 0; j < a->count; j++) {
        state_of(a, statement->target)[j] = -1;
      }
      state_of(a, statement->target)[k] = step(a, row, statement->target, -1);
      show(a, row, statement->target);
    }
    return;
  }
  if (av_strs_contains(&program->sinks, statement->callee)) {
    report(a, statement);
  }
  const Function *function = find_function(program, statement->callee);
  if (function != NULL) {
    if (av_strs_contains(&a->calling, function->name)) {
      av_fail("recursion is not supported");
    }
    av_push(&a->calling, function->name);
    const int nargs = statement->operands.len;
    int *arriving = AV_NEW(int, nargs * a->count + 1);
    for (int j = 0; j < nargs; j++) {  // read every argument before any parameter is written
      const Operand *op = &statement->operands.items[j];
      for (int k = 0; k < a->count; k++) {
        arriving[j * a->count + k] = op->variable == -1 ? -1 : state_of(a, op->variable)[k];
      }
    }
    for (int j = 0; j < function->locals.len; j++) {
      for (int k = 0; k < a->count; k++) {
        state_of(a, function->locals.items[j])[k] = -1;
      }
    }
    for (int p = 0; p < function->params.len; p++) {
      const int parameter = function->params.items[p];
      for (int k = 0; k < a->count; k++) {
        const int before = arriving[p * a->count + k];
        state_of(a, parameter)[k] = before == -1 ? -1 : step(a, function->header_row, parameter, before);
      }
      show(a, function->header_row, parameter);
    }
    static_block(a, &function->body);
    show(a, function->return_row, function->result);
    a->calling.len--;
    if (statement->target != -1) {
      const Operand result = {function->result, false, 0};
      assign(a, row, statement->target, &result, 1);
    }
    return;
  }
  if (statement->target == -1) {
    return;
  }
  if (av_strs_contains(&program->sanitisers, statement->callee) ||
      av_strs_contains(&program->sinks, statement->callee)) {
    for (int k = 0; k < a->count; k++) {
      state_of(a, statement->target)[k] = -1;  // whatever went in, the result is clean
    }
    show(a, row, statement->target);
  } else {
    assign(a, row, statement->target, statement->operands.items, statement->operands.len);  // an unknown function: assume the worst
  }
}

static void static_block(StaticAnalysis *a, const Statements *statements) {
  for (int s = 0; s < statements->len; s++) {
    const Statement *statement = &statements->items[s];
    if (strcmp(statement->kind, "def") == 0) {
      assign(a, statement->row, statement->target, statement->operands.items, statement->operands.len);
    } else if (strcmp(statement->kind, "call") == 0) {
      static_call(a, statement);
    } else {
      int *before = copy_states(a);
      static_block(a, &statement->then);
      int *after_then = copy_states(a);
      a->state = before;
      static_block(a, &statement->otherwise);
      for (int k = 0; k < a->nvars * a->count; k++) {  // tainted after the `if` when tainted at the end of either arm
        if (after_then[k] != -1) {
          a->state[k] = after_then[k];
        }
      }
    }
  }
}

// Execute the program once, with a set of taint labels beside every value.
//
// A value is a number, or nothing for text, whose content is not modelled.
typedef struct {
  bool has;
  int value;
} Value;

typedef struct {
  const Program *program;
  AvGrid *table;
  int ran;  // the column that shows which lines ran
  Value *value;
  int *taint;  // bit k is set when label k is on the value
  int depth;
  Flows happened;  // (label, row of the sink) for every tainted sink call
} Run;

// The value of an operand: a number, or nothing for text.
static Value read_operand(const Run *r, const Operand *op) {
  return op->variable == -1 ? (Value){op->has_number, op->number} : r->value[op->variable];
}

static bool compare(const Run *r, const Statement *statement) {
  const Value left = read_operand(r, &statement->operands.items[0]);
  const Value right = read_operand(r, &statement->operands.items[1]);
  if (!left.has || !right.has) {
    av_fail("a condition must compare numbers");
  }
  if (strcmp(statement->comparison, "==") == 0) {
    return left.value == right.value;
  }
  if (strcmp(statement->comparison, "!=") == 0) {
    return left.value != right.value;
  }
  if (strcmp(statement->comparison, "<") == 0) {
    return left.value < right.value;
  }
  if (strcmp(statement->comparison, ">") == 0) {
    return left.value > right.value;
  }
  av_fail("unknown comparison %s", statement->comparison);
}

static void run_block(Run *r, const Statements *statements) {
  const Program *program = r->program;
  for (int s = 0; s < statements->len; s++) {
    const Statement *statement = &statements->items[s];
    av_grid_set_text(r->table, statement->row, r->ran, "✓");
    if (strcmp(statement->kind, "if") == 0) {
      run_block(r, compare(r, statement) ? &statement->then : &statement->otherwise);
      continue;
    }
    Value value = {false, 0};
    int taint = 0;
    for (int k = 0; k < statement->operands.len; k++) {
      const Operand *op = &statement->operands.items[k];
      const Value number = read_operand(r, op);
      taint |= op->variable == -1 ? 0 : r->taint[op->variable];
      if (strcmp(statement->kind, "def") == 0) {  // a sum of numbers is a number; anything else is text
        if (k == 0) {
          value = number;
        } else if (value.has && number.has) {
          value.value = value.value + number.value;
        } else {
          value = (Value){false, 0};
        }
      }
    }
    if (strcmp(statement->kind, "call") == 0) {
      const Function *function = find_function(program, statement->callee);
      if (av_strs_contains(&program->sources, statement->callee)) {
        taint = 1 << label_of(program, statement->row);
      } else if (av_strs_contains(&program->sinks, statement->callee)) {
        for (int k = 0; k < program->source_rows.len; k++) {
          const Flow flow = {k, statement->row};
          if ((taint >> k & 1) != 0 && !has_flow(&r->happened, flow)) {
            av_push(&r->happened, flow);
          }
        }
        taint = 0;
      } else if (av_strs_contains(&program->sanitisers, statement->callee)) {
        taint = 0;
      } else if (function != NULL) {
        r->depth++;
        if (r->depth > 20) {
          av_fail("recursion is not supported");
        }
        const int nargs = statement->operands.len;
        Value *values = AV_NEW(Value, nargs + 1);
        int *taints = AV_NEW(int, nargs + 1);
        for (int j = 0; j < nargs; j++) {
          const Operand *op = &statement->operands.items[j];
          values[j] = read_operand(r, op);
          taints[j] = op->variable == -1 ? 0 : r->taint[op->variable];
        }
        for (int p = 0; p < function->params.len; p++) {
          r->value[function->params.items[p]] = values[p];
          r->taint[function->params.items[p]] = taints[p];
        }
        av_grid_set_text(r->table, function->header_row, r->ran, "✓");
        run_block(r, &function->body);
        av_grid_set_text(r->table, function->return_row, r->ran, "✓");
        value = r->value[function->result];
        taint = r->taint[function->result];
        r->depth--;
      }
    }
    if (statement->target != -1) {
      r->value[statement->target] = value;
      r->taint[statement->target] = taint;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Tainted");
  av_legend(t, "done", "Clean");
  av_legend(t, "path", "On a reported flow");
  av_legend(t, "visited", "Did not happen in the run");
  Program *program = AV_NEW(Program, 1);
  new_program(program, input);
  const int nvars = program->variables.len;
  const char **columns = AV_NEW(const char *, nvars + 1);
  for (int v = 0; v < nvars; v++) {
    columns[v] = program->variables.items[v];
  }
  columns[nvars] = "ran";
  AvGrid *table = av_table(t, "code", program->labels.items, program->labels.len, columns, nvars + 1);
  static const char *const no_rows[] = {""};
  const char *flow_columns[] = {"steps", "in the run"};
  AvGrid *flows = av_table(t, "flows", no_rows, 0, flow_columns, 2);
  StaticAnalysis analysis;
  new_static(&analysis, program, table, flows, t);
  static_block(&analysis, &program->body);
  if (analysis.found.len == 0) {
    av_note(t, "No tainted value reaches a sink on any path through the program");
  }
  av_note(t, "Now one real run of the program, to see which lines execute and what the sinks really receive");
  Run real = {program, table, nvars, AV_NEW(Value, nvars + 1), AV_NEW(int, nvars + 1), 0, {0}};
  run_block(&real, &program->body);
  int confirmed = 0;
  for (int k = 0; k < analysis.found.len; k++) {
    if (has_flow(&real.happened, analysis.found.items[k])) {
      confirmed++;
      av_grid_set_text(flows, k, 1, "yes");
      av_grid_mark(flows, k, 1, "target");
    } else {
      av_grid_set_text(flows, k, 1, "no");
      av_grid_mark(flows, k, 1, "visited");
    }
  }
  av_set(t, "flows reported", av_int(analysis.found.len));
  av_set(t, "flows in the run", av_int(confirmed));
  if (confirmed < analysis.found.len) {
    av_note(t,
            "A reported flow did not happen: the analysis follows both arms of every branch, whatever the "
            "condition says. It may raise a false alarm, but it does not miss a flow");
  }
}

ALGOVIZ_TOPIC("developer-tools/taint-tracking", run);
