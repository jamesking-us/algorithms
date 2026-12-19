// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
#include <stdlib.h>

#include "algoviz/topic.h"

// The columns of the program table.
enum { WHEN = 0, RESULT = 1, LEFT = 2, OP = 3, RIGHT = 4 };

typedef AvStrs Line;
typedef AV_VEC(Line) Program;

typedef struct {
  AvInts args;
  int expect;
} Test;
typedef AV_VEC(Test) Tests;

typedef struct {
  int last;
  AV_VEC(bool) ran;
} Run;

typedef struct {
  int line;  // -1 when no patch was found
  int column;
  const char *text;
} Patch;

// A change to try: a column and its new text.
typedef struct {
  int column;
  const char *text;
} Change;
typedef AV_VEC(Change) Changes;

// The near relatives of an operator: what a slip of the hand might have typed instead.
static AvStrs swaps(const char *op) {
  AvStrs out = {0};
  if (strcmp(op, "<") == 0) {
    av_push(&out, "<=");
    av_push(&out, ">=");
  } else if (strcmp(op, "<=") == 0) {
    av_push(&out, "<");
    av_push(&out, ">");
  } else if (strcmp(op, ">") == 0) {
    av_push(&out, ">=");
    av_push(&out, "<=");
  } else if (strcmp(op, ">=") == 0) {
    av_push(&out, ">");
    av_push(&out, "<");
  } else if (strcmp(op, "==") == 0) {
    av_push(&out, "!=");
  } else if (strcmp(op, "!=") == 0) {
    av_push(&out, "==");
  } else if (strcmp(op, "+") == 0) {
    av_push(&out, "-");
  } else if (strcmp(op, "-") == 0) {
    av_push(&out, "+");
  } else if (strcmp(op, "*") == 0) {
    av_push(&out, "+");
  }
  return out;
}

// Constants are written as digits, perhaps with a minus sign; anything else names a variable.
static bool is_number(const char *text) { return text[0] == '-' || (text[0] >= '0' && text[0] <= '9'); }

static int to_int(const char *text) { return (int)strtol(text, NULL, 10); }

typedef struct {
  AvStrs names;
  AvInts values;
} Values;

static int value_of(const Values *values, const char *text) {
  if (is_number(text)) {
    return to_int(text);
  }
  const int found = av_strs_index(&values->names, text);
  return found < 0 ? 0 : values->values.items[found];
}

static void assign(Values *values, const char *name, int value) {
  const int found = av_strs_index(&values->names, name);
  if (found < 0) {
    av_push(&values->names, name);
    av_push(&values->values, value);
  } else {
    values->values.items[found] = value;
  }
}

// Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
// `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
// variable that is 0. Returns the last value assigned and, for every line, whether it ran.
static Run execute(const Program *program, const AvStrs *names, const AvInts *args) {
  Values values = {{0}, {0}};
  for (int k = 0; k < names->len; k++) {
    assign(&values, names->items[k], args->items[k]);
  }
  Run run = {0, {0}};
  for (int l = 0; l < program->len; l++) {
    const Line *line = &program->items[l];
    const char *when = line->items[WHEN];
    if (when[0] != '\0' && (when[0] == '!' ? value_of(&values, when + 1) != 0 : value_of(&values, when) == 0)) {
      av_push(&run.ran, false);
      continue;
    }
    av_push(&run.ran, true);
    const int left = value_of(&values, line->items[LEFT]);
    const int right = value_of(&values, line->items[RIGHT]);
    const char *op = line->items[OP];
    if (strcmp(op, "+") == 0) {
      run.last = left + right;
    } else if (strcmp(op, "-") == 0) {
      run.last = left - right;
    } else if (strcmp(op, "*") == 0) {
      run.last = left * right;
    } else if (strcmp(op, "<") == 0) {
      run.last = left < right ? 1 : 0;
    } else if (strcmp(op, "<=") == 0) {
      run.last = left <= right ? 1 : 0;
    } else if (strcmp(op, ">") == 0) {
      run.last = left > right ? 1 : 0;
    } else if (strcmp(op, ">=") == 0) {
      run.last = left >= right ? 1 : 0;
    } else if (strcmp(op, "==") == 0) {
      run.last = left == right ? 1 : 0;
    } else {
      run.last = left != right ? 1 : 0;
    }
    assign(&values, line->items[RESULT], run.last);
  }
  return run;
}

// The Tarantula score of a line, in percent: the share of the failing tests that run it, against
// that share plus the share of the passing tests that run it. 0 if no failing test runs the line.
static int suspiciousness(int failed_here, int failed, int passed_here, int passed) {
  if (failed_here == 0) {
    return 0;
  }
  if (passed_here == 0) {
    return 100;
  }
  return (100 * failed_here * passed) / (failed_here * passed + passed_here * failed);
}

// Every small change to try on one line, as (column, new text): the operator replaced by each of
// its near relatives, then each constant moved up and down by one.
static Changes patches_at(const Line *line) {
  Changes changes = {0};
  const AvStrs others = swaps(line->items[OP]);
  for (int k = 0; k < others.len; k++) {
    Change change = {OP, others.items[k]};
    av_push(&changes, change);
  }
  static const int columns[] = {LEFT, RIGHT};
  for (int c = 0; c < 2; c++) {
    const int column = columns[c];
    const char *text = line->items[column];
    if (is_number(text)) {
      Change up = {column, av_format("%d", to_int(text) + 1)};
      av_push(&changes, up);
      Change down = {column, av_format("%d", to_int(text) - 1)};
      av_push(&changes, down);
    }
  }
  return changes;
}

// The number of the first test the program fails, or -1 if it passes them all.
static int first_failure(const Program *program, const AvStrs *names, const Tests *tests) {
  for (int k = 0; k < tests->len; k++) {
    if (execute(program, names, &tests->items[k].args).last != tests->items[k].expect) {
      return k;
    }
  }
  return -1;
}

// Run every test, record the lines it executes, and score each line. Returns the scores.
static AvInts localise(const Program *program, const AvStrs *names, const Tests *tests, AvGrid *spectrum) {
  const int lines = program->len;
  const int count = tests->len;
  int failed = 0;
  int *failed_here = AV_NEW(int, lines + 1);
  int *passed_here = AV_NEW(int, lines + 1);
  for (int k = 0; k < count; k++) {
    const Test *test = &tests->items[k];
    const Run run = execute(program, names, &test->args);
    const bool fails = run.last != test->expect;
    failed += fails ? 1 : 0;
    av_grid_set_text(spectrum, 0, k, fails ? "fail" : "pass");
    av_grid_mark(spectrum, 0, k, fails ? "target" : "done");
    for (int at = 0; at < lines; at++) {
      if (run.ran.items[at]) {
        av_grid_set_text(spectrum, at + 1, k, "ran");
        if (fails) {
          failed_here[at]++;
        } else {
          passed_here[at]++;
        }
      }
    }
  }
  AvInts scores = {0};
  for (int at = 0; at < lines; at++) {
    av_push(&scores, suspiciousness(failed_here[at], failed, passed_here[at], count - failed));
    av_grid_set(spectrum, at + 1, count, av_last(&scores));
  }
  return scores;
}

// The lines some failing test runs, most suspicious first; equal scores keep the order of the program.
static AvInts by_suspicion(const AvInts *scores) {
  AvInts order = {0};
  for (int at = 0; at < scores->len; at++) {
    if (scores->items[at] > 0) {
      av_push(&order, at);
    }
  }
  for (int i = 1; i < order.len; i++) {  // insertion sort: stable, and the list is short
    int j = i;
    while (j > 0 && scores->items[order.items[j - 1]] < scores->items[order.items[j]]) {
      const int swap = order.items[j - 1];
      order.items[j - 1] = order.items[j];
      order.items[j] = swap;
      j--;
    }
  }
  return order;
}

// Try the changes line by line in order of suspicion; validate each by running the tests. The first
// change that passes them all is left in the program and returned.
static Patch repair(Program *program, const AvStrs *names, const Tests *tests, const AvInts *scores, AvGrid *code,
                    AvGrid *spectrum, AvGrid *tried, AvTracer *t) {
  const int count = tests->len;
  int attempts = 0;
  const AvInts order = by_suspicion(scores);
  for (int o = 0; o < order.len; o++) {
    const int at = order.items[o];
    Line *line = &program->items[at];
    av_grid_mark(spectrum, at + 1, count, "pivot");
    const Changes changes = patches_at(line);
    for (int c = 0; c < changes.len; c++) {
      const int column = changes.items[c].column;
      const char *text = changes.items[c].text;
      const char *original = line->items[column];
      line->items[column] = text;  // make the candidate
      av_grid_set_text(code, at, column, text);
      av_grid_mark(code, at, column, "pivot");
      attempts++;
      const int row = av_grid_add_row(tried, av_format("%d: line %d, %s to %s", attempts, at + 1, original, text));
      const int failed = first_failure(program, names, tests);
      const int last = failed < 0 ? count - 1 : failed;
      for (int k = 0; k <= last; k++) {  // a run stops at the first failing test
        av_grid_set_text(tried, row, k, k == failed ? "fail" : "pass");
      }
      av_set(t, "candidates", av_int(attempts));
      if (failed < 0) {
        av_grid_set_text(tried, row, count, "keep");
        av_grid_mark(tried, row, count, "path");
        av_grid_mark(code, at, column, "path");
        Patch patch = {at, column, text};
        return patch;
      }
      av_grid_set_text(tried, row, count, "drop");
      line->items[column] = original;  // and put the code back
      av_grid_set_text(code, at, column, original);
      av_grid_mark(code, at, column, "idle");
    }
    av_grid_mark(spectrum, at + 1, count, "visited");
  }
  Patch none = {-1, 0, ""};
  return none;
}

static const char *test_label(const Test *test) {
  const char *text = "f(";
  for (int k = 0; k < test->args.len; k++) {
    text = av_format("%s%s%d", text, k > 0 ? ", " : "", test->args.items[k]);
  }
  return av_format("%s) = %d", text, test->expect);
}

static Tests tests_of(const AvJson *list) {
  Tests tests = {0};
  for (int i = 0; i < av_len(list); i++) {
    const AvJson *item = av_at(list, i);
    Test test = {{0}, 0};
    const AvJson *args = av_get(item, "args");
    for (int k = 0; k < av_len(args); k++) {
      av_push(&test.args, (int)av_as_int(av_at(args, k)));
    }
    test.expect = (int)av_get_int(item, "expect");
    av_push(&tests, test);
  }
  return tests;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Failing");
  av_legend(t, "done", "Passing");
  av_legend(t, "pivot", "Being changed");
  av_legend(t, "visited", "No fix here");
  av_legend(t, "path", "Patch");
  Program program = {0};
  Program given = {0};  // a copy of each line, kept as it was given
  const AvJson *rows_json = av_get(input, "program");
  for (int r = 0; r < av_len(rows_json); r++) {
    const AvJson *row = av_at(rows_json, r);
    Line line = {0};
    Line copy = {0};
    for (int k = 0; k < av_len(row); k++) {
      av_push(&line, av_as_str(av_at(row, k)));
      av_push(&copy, av_as_str(av_at(row, k)));
    }
    av_push(&program, line);
    av_push(&given, copy);
  }
  AvStrs names = {0};
  const AvJson *inputs = av_get(input, "inputs");
  for (int k = 0; k < av_len(inputs); k++) {
    av_push(&names, av_as_str(av_at(inputs, k)));
  }
  const Tests tests = tests_of(av_get(input, "tests"));
  const Tests held_out = tests_of(av_get(input, "held_out"));
  AvStrs lines = {0};
  for (int at = 0; at < program.len; at++) {
    av_push(&lines, av_format("line %d", at + 1));
  }
  static const char *const no_rows[] = {""};
  static const char *const code_columns[] = {"when", "result", "left", "op", "right"};
  AvGrid *code = av_table(t, "program", lines.len > 0 ? lines.items : no_rows, lines.len, code_columns, 5);
  for (int at = 0; at < program.len; at++) {
    for (int column = 0; column < program.items[at].len; column++) {
      if (program.items[at].items[column][0] != '\0') {
        av_grid_set_text(code, at, column, program.items[at].items[column]);
      }
    }
  }
  AvStrs labels = {0};
  for (int k = 0; k < tests.len; k++) {
    av_push(&labels, test_label(&tests.items[k]));
  }
  AvStrs rows = {0};
  av_push(&rows, "verdict");
  for (int k = 0; k < lines.len; k++) av_push(&rows, lines.items[k]);
  AvStrs columns = {0};
  for (int k = 0; k < labels.len; k++) av_push(&columns, labels.items[k]);
  av_push(&columns, "suspicion");
  AvGrid *spectrum = av_table(t, "spectrum", rows.items, rows.len, columns.items, columns.len);
  const AvInts scores = localise(&program, &names, &tests, spectrum);
  if (first_failure(&program, &names, &tests) < 0) {
    av_note(t, av_format("The program passes all %d tests: there is nothing to repair", tests.len));
    return;
  }
  av_note(t,
          "Lines that failing tests run and passing tests do not are the most suspicious. Try small changes there first");
  columns.items[columns.len - 1] = "verdict";
  AvGrid *tried = av_table(t, "patches", no_rows, 0, columns.items, columns.len);
  const Patch patch = repair(&program, &names, &tests, &scores, code, spectrum, tried, t);
  if (patch.line < 0) {
    av_note(t, "No single small change passes every test: the fix is outside what this search can try");
    return;
  }
  av_note(t, av_format("Line %d with %s changed to %s passes all %d tests", patch.line + 1,
                       given.items[patch.line].items[patch.column], patch.text, tests.len));
  for (int k = 0; k < held_out.len; k++) {
    const Test *test = &held_out.items[k];
    const int result = execute(&program, &names, &test->args).last;
    if (result != test->expect) {
      av_note(t, av_format("But on a test that was held back, %s, the patched program gives %d: the patch fits the "
                           "tests, not the intent",
                           test_label(test), result));
      return;
    }
  }
  if (held_out.len > 0) {
    const int count = held_out.len;
    av_note(t, av_format("It also passes the %d%s held back", count, count == 1 ? " test that was" : " tests that were"));
  }
}

ALGOVIZ_TOPIC("developer-tools/automated-program-repair", run);
