// Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
// tests notice. Each mutant is the function with one small change: one operator swapped or one constant
// moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
// share of mutants killed is the mutation score.
#include <stdlib.h>

#include "algoviz/topic.h"

enum { RESULT = 0, LEFT = 1, OP = 2, RIGHT = 3, ELSE = 4 };  // the columns of the program table

typedef AvStrs Line;

typedef struct {
  Line *lines;
  int count;
} Program;

typedef struct {
  const int *args;
  int arg_count;
  int expect;
} Test;

typedef struct {
  int line;
  int column;
  const char *text;
} Change;

typedef AV_VEC(Change) Changes;

static bool equal(const char *a, const char *b) { return strcmp(a, b) == 0; }

// The near relatives each operator is swapped for.
static const struct {
  const char *op;
  int count;
  const char *others[2];
} SWAPS[] = {
    {"<", 2, {"<=", ">="}}, {"<=", 2, {"<", ">"}}, {">", 2, {">=", "<="}}, {">=", 2, {">", "<"}}, {"==", 1, {"!="}},
    {"!=", 1, {"=="}},      {"+", 1, {"-"}},       {"-", 1, {"+"}},        {"*", 1, {"+"}},
};

// How many relatives `op` has; they are put in `out`.
static int swaps(const char *op, const char **out) {
  for (size_t k = 0; k < sizeof SWAPS / sizeof SWAPS[0]; k++) {
    if (equal(op, SWAPS[k].op)) {
      for (int i = 0; i < SWAPS[k].count; i++) out[i] = SWAPS[k].others[i];
      return SWAPS[k].count;
    }
  }
  return 0;
}

// Constants are written as digits, perhaps with a minus sign; anything else names a variable.
static bool is_number(const char *text) { return text[0] == '-' || (text[0] >= '0' && text[0] <= '9'); }

// The variables set so far, by name, in the order they were first set.
typedef struct {
  AvStrs names;
  AV_VEC(long long) values;
} Values;

static void assign(Values *values, const char *name, long long value) {
  const int at = av_strs_index(&values->names, name);
  if (at >= 0) {
    values->values.items[at] = value;
  } else {
    av_push(&values->names, name);
    av_push(&values->values, value);
  }
}

static long long value(const char *text, const Values *values) {
  if (is_number(text)) return strtoll(text, NULL, 10);
  const int at = av_strs_index(&values->names, text);
  if (at < 0) av_fail("no variable named %s", text);
  return values->values.items[at];
}

// Run the program on one input. Each line is [result, left, op, right] or, for a choice,
// [result, condition, "?", if true, if false]. The value of the last line is returned.
static long long evaluate(const Program *program, const AvStrs *names, const int *args) {
  Values values = {{0}, {0}};
  for (int i = 0; i < names->len; i++) assign(&values, names->items[i], args[i]);
  long long last = 0;
  for (int at = 0; at < program->count; at++) {
    const Line *line = &program->lines[at];
    const long long left = value(line->items[LEFT], &values);
    const char *op = line->items[OP];
    if (equal(op, "?")) {
      last = left != 0 ? value(line->items[RIGHT], &values) : value(line->items[ELSE], &values);
    } else {
      const long long right = value(line->items[RIGHT], &values);
      if (equal(op, "+")) {
        last = left + right;
      } else if (equal(op, "-")) {
        last = left - right;
      } else if (equal(op, "*")) {
        last = left * right;
      } else if (equal(op, "<")) {
        last = left < right ? 1 : 0;
      } else if (equal(op, "<=")) {
        last = left <= right ? 1 : 0;
      } else if (equal(op, ">")) {
        last = left > right ? 1 : 0;
      } else if (equal(op, ">=")) {
        last = left >= right ? 1 : 0;
      } else if (equal(op, "==")) {
        last = left == right ? 1 : 0;
      } else {
        last = left != right ? 1 : 0;
      }
    }
    assign(&values, line->items[RESULT], last);
  }
  return last;
}

// Every single change to try, as (line, column, new text): each operator replaced by its near relatives,
// and each constant moved up and down by one.
static Changes mutations(const Program *program) {
  Changes changes = {0};
  for (int at = 0; at < program->count; at++) {
    const Line *line = &program->lines[at];
    const char *others[2];
    const int count = swaps(line->items[OP], others);
    for (int k = 0; k < count; k++) av_push(&changes, (Change){at, OP, others[k]});
    for (int column = LEFT; column < line->len; column++) {
      if (column != OP && is_number(line->items[column])) {
        const long long constant = strtoll(line->items[column], NULL, 10);
        av_push(&changes, (Change){at, column, av_format("%lld", constant + 1)});
        av_push(&changes, (Change){at, column, av_format("%lld", constant - 1)});
      }
    }
  }
  return changes;
}

// The number of the first test the program fails, or -1 if it passes them all.
static int first_failure(const Program *program, const AvStrs *names, const Test *tests, int test_count) {
  for (int k = 0; k < test_count; k++) {
    if (evaluate(program, names, tests[k].args) != tests[k].expect) return k;
  }
  return -1;
}

// Run the suite on every mutant. Return how many were killed, and how many there were in *total.
static int mutation_score(Program *program, const AvStrs *names, const Test *tests, int test_count, AvGrid *code,
                          AvGrid *results, AvTracer *t, int *total) {
  int killed = 0;
  const Changes changes = mutations(program);
  const int verdict = test_count;
  for (int number = 0; number < changes.len; number++) {
    const Change *change = &changes.items[number];
    const char **cell = &program->lines[change->line].items[change->column];
    const char *original = *cell;
    *cell = change->text;  // make the mutant
    av_grid_set_text(code, change->line, change->column, change->text);
    av_grid_mark(code, change->line, change->column, "pivot");
    const int row = av_grid_add_row(
        results, av_format("%d: line %d, %s to %s", number + 1, change->line + 1, original, change->text));
    const int failed = first_failure(program, names, tests, test_count);
    const int last = failed < 0 ? verdict - 1 : failed;
    for (int k = 0; k <= last; k++) {  // a run stops at the first failing test
      av_grid_set_text(results, row, k, k == failed ? "fail" : "pass");
    }
    if (failed >= 0) {
      killed++;
      av_grid_set_text(results, row, verdict, "dead");
      av_grid_mark(results, row, verdict, "done");
    } else {
      av_grid_set_text(results, row, verdict, "live");
      av_grid_mark(results, row, verdict, "rejected");
    }
    *cell = original;  // and put the code back
    av_grid_set_text(code, change->line, change->column, original);
    av_grid_mark(code, change->line, change->column, "idle");
    av_set(t, "killed", av_str(av_format("%d of %d", killed, number + 1)));
  }
  *total = changes.len;
  return killed;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Killed");
  av_legend(t, "rejected", "Survived");
  av_legend(t, "pivot", "Mutated");
  const AvJson *program_list = av_get(input, "program");
  Program program = {AV_NEW(Line, av_len(program_list)), av_len(program_list)};
  for (int at = 0; at < program.count; at++) {
    const AvJson *line = av_at(program_list, at);
    for (int k = 0; k < av_len(line); k++) av_push(&program.lines[at], av_at_str(line, k));
  }
  AvStrs names = {0};
  const AvJson *input_names = av_get(input, "inputs");
  for (int k = 0; k < av_len(input_names); k++) av_push(&names, av_at_str(input_names, k));
  const AvJson *test_list = av_get(input, "tests");
  const int test_count = av_len(test_list);
  Test *tests = AV_NEW(Test, test_count);
  for (int k = 0; k < test_count; k++) {
    const AvJson *test = av_at(test_list, k);
    tests[k] = (Test){av_as_ints(av_get(test, "args")), av_len(av_get(test, "args")), (int)av_get_int(test, "expect")};
  }
  const char **rows = AV_NEW(const char *, program.count);
  for (int at = 0; at < program.count; at++) rows[at] = av_format("%d", at + 1);
  static const char *const code_columns[] = {"result", "left", "op", "right", "else"};
  AvGrid *code = av_table(t, "program", rows, program.count, code_columns, 5);
  for (int at = 0; at < program.count; at++) {
    const Line *line = &program.lines[at];
    for (int column = 0; column < line->len; column++) av_grid_set_text(code, at, column, line->items[column]);
  }
  const char **columns = AV_NEW(const char *, test_count + 1);
  for (int k = 0; k < test_count; k++) {
    const char *label = "f(";
    for (int i = 0; i < tests[k].arg_count; i++) label = av_format("%s%s%d", label, i > 0 ? ", " : "", tests[k].args[i]);
    columns[k] = av_format("%s) = %d", label, tests[k].expect);
  }
  columns[test_count] = "verdict";
  static const char *const no_rows[1] = {NULL};
  AvGrid *results = av_table(t, "mutants", no_rows, 0, columns, test_count + 1);
  const int failed = first_failure(&program, &names, tests, test_count);
  if (failed >= 0) {
    av_notef(t, "The unchanged program fails test %d (%s): the suite must pass before mutants mean anything", failed + 1,
             columns[failed]);
    return;
  }
  av_notef(t, "The unchanged program passes all %d tests. Now change it, one small thing at a time", test_count);
  int total = 0;
  const int killed = mutation_score(&program, &names, tests, test_count, code, results, t, &total);
  if (total == 0) {
    av_note(t, "There is nothing to mutate in this program");
  } else if (killed == total) {
    av_notef(t, "All %d mutants are killed: every small change to the code makes some test fail", total);
  } else {
    const int alive = total - killed;
    av_notef(t, "Mutation score %d of %d: %d %s, so the tests would not notice %s to the code", killed, total, alive,
             alive == 1 ? "mutant survives" : "mutants survive", alive == 1 ? "that change" : "those changes");
  }
}

ALGOVIZ_TOPIC("agents/mutation-testing", run);
