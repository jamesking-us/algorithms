// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
#include "algoviz/topic.h"

static int apply_op(const char *op, int a, int b) {
  if (strcmp(op, "+") == 0) {
    return a + b;
  }
  if (strcmp(op, "-") == 0) {
    return a - b;
  }
  if (strcmp(op, "*") == 0) {
    return a * b;
  }
  if (strcmp(op, "max") == 0) {
    return a > b ? a : b;
  }
  av_fail("unknown operator: %s", op);
}

// An input, a constant, or an operator applied to two smaller expressions of the bank.
typedef struct {
  const char *text;
  int size;  // the number of inputs, constants and operators in it
  AvInts values;  // its output on each example: its behaviour
  const char *op;
  int left;  // positions in the bank
  int right;
  int argument;  // which input it is, if it is one
  int constant;
  int row;  // its row in the table, if it is shown
} Expression;
typedef AV_VEC(Expression) Expressions;

static Expression new_expression(void) {
  Expression e = {"", 1, {0}, "", -1, -1, -1, 0, -1};
  return e;
}

typedef struct {
  AvInts args;
  int want;
} Example;
typedef AV_VEC(Example) Examples;

static Examples examples_of(const AvJson *list) {
  Examples examples = {0};
  for (int i = 0; i < av_len(list); i++) {
    const AvJson *item = av_at(list, i);
    Example example = {{0}, 0};
    const AvJson *args = av_get(item, "args");
    for (int k = 0; k < av_len(args); k++) {
      av_push(&example.args, (int)av_as_int(av_at(args, k)));
    }
    example.want = (int)av_get_int(item, "want");
    av_push(&examples, example);
  }
  return examples;
}

static AvStrs strings_of(const AvJson *list) {
  AvStrs items = {0};
  for (int k = 0; k < av_len(list); k++) {
    av_push(&items, av_as_str(av_at(list, k)));
  }
  return items;
}

static const char *label(const AvStrs *names, const AvInts *args) {
  const char *text = "";
  for (int k = 0; k < names->len; k++) {
    text = av_format("%s%s%s=%d", text, k > 0 ? ", " : "", names->items[k], args->items[k]);
  }
  return text;
}

static AvStrs labels(const AvStrs *names, const Examples *examples, const char *prefix) {
  AvStrs result = {0};
  for (int k = 0; k < examples->len; k++) {
    av_push(&result, av_format("%s%s", prefix, label(names, &examples->items[k].args)));
  }
  return result;
}

static bool same_values(const AvInts *a, const AvInts *b) {
  if (a->len != b->len) return false;
  for (int k = 0; k < a->len; k++) {
    if (a->items[k] != b->items[k]) return false;
  }
  return true;
}

typedef struct {
  AvTracer *t;
  AvStrs names;
  AvInts constants;
  AvStrs operators;
  Examples examples;
  AvInts wanted;
  bool prune;
  int detail_size;
  int max_candidates;
  bool capped;
  Expressions bank;
  AvInts *sized;  // sized[s] lists the bank positions of the expressions of size s
  int tried;
  AvGrid *table;
  AvGrid *sizes;
} Synthesiser;

static int example_count(const Synthesiser *s) { return s->examples.len; }

static Synthesiser *make_synthesiser(const AvJson *input, AvTracer *t) {
  Synthesiser *s = AV_NEW(Synthesiser, 1);
  s->t = t;
  s->names = strings_of(av_get(input, "inputs"));
  s->operators = strings_of(av_get(input, "operators"));
  s->examples = examples_of(av_get(input, "examples"));
  s->prune = av_get_bool(input, "prune");
  s->detail_size = (int)av_get_int(input, "detail_size");
  s->max_candidates = (int)av_get_int(input, "max_candidates");
  static const char *const no_rows[] = {""};
  const AvStrs columns = labels(&s->names, &s->examples, "");
  s->table = av_table(t, "bank", no_rows, 0, columns.items, columns.len);
  static const char *const size_columns[] = {"tried", "kept"};
  s->sizes = av_table(t, "sizes", no_rows, 0, size_columns, 2);
  const AvJson *constants = av_get(input, "constants");
  for (int k = 0; k < av_len(constants); k++) {
    av_push(&s->constants, (int)av_as_int(av_at(constants, k)));
  }
  for (int k = 0; k < s->examples.len; k++) {
    av_push(&s->wanted, s->examples.items[k].want);
  }
  const int row = av_grid_add_row(s->table, "wanted");
  for (int k = 0; k < example_count(s); k++) {
    av_grid_set(s->table, row, k, s->wanted.items[k]);
    av_grid_mark(s->table, row, k, "target");
  }
  return s;
}

// Give an expression a row in the table: its output on each example.
static void show(Synthesiser *s, Expression *e) {
  e->row = av_grid_add_row(s->table, e->text);
  for (int k = 0; k < example_count(s); k++) {
    const int value = e->values.items[k];
    av_grid_set(s->table, e->row, k, value);
    if (value == s->wanted.items[k]) {
      av_grid_mark(s->table, e->row, k, "done");
    }
  }
}

static const char *bracketed(const Expression *e) {
  return e->size == 1 || strcmp(e->op, "max") == 0 ? e->text : av_format("(%s)", e->text);
}

static Expression combine(const Synthesiser *s, const char *op, int left, int right) {
  const Expression *a = &s->bank.items[left];
  const Expression *b = &s->bank.items[right];
  Expression e = new_expression();
  for (int k = 0; k < s->examples.len; k++) {
    av_push(&e.values, apply_op(op, a->values.items[k], b->values.items[k]));
  }
  e.text = strcmp(op, "max") == 0 ? av_format("max(%s, %s)", a->text, b->text)
                                  : av_format("%s %s %s", bracketed(a), op, bracketed(b));
  e.size = a->size + b->size + 1;
  e.op = op;
  e.left = left;
  e.right = right;
  return e;
}

// The position of a kept expression with exactly these outputs, or -1.
static int twin(const Synthesiser *s, const AvInts *values) {
  for (int position = 0; position < s->bank.len; position++) {
    if (same_values(&s->bank.items[position].values, values)) {
      return position;
    }
  }
  return -1;
}

// Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
// otherwise keep it. Returns whether it is the program wanted.
static bool consider(Synthesiser *s, Expression e, bool detailed) {
  s->tried++;
  const int same = s->prune ? twin(s, &e.values) : -1;
  if (same != -1) {
    if (detailed) {
      const Expression *kept = &s->bank.items[same];
      av_set(s->t, "candidate", av_str(av_format("%s behaves like %s: dropped", e.text, kept->text)));
      if (kept->row != -1) {
        av_grid_get(s->table, kept->row, 0);
      }
    }
    return false;
  }
  av_push(&s->bank, e);
  av_push(&s->sized[e.size], s->bank.len - 1);
  if (detailed) {
    av_set(s->t, "candidate", av_str(av_format("%s: kept", e.text)));
    show(s, &s->bank.items[s->bank.len - 1]);
  }
  return same_values(&e.values, &s->wanted);
}

// Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
// (returns true) or at the limit on candidates (sets `capped`).
static bool grow(Synthesiser *s, int size, bool detailed) {
  if (size == 1) {
    for (int k = 0; k < s->names.len; k++) {
      Expression e = new_expression();
      e.text = s->names.items[k];
      for (int x = 0; x < s->examples.len; x++) {
        av_push(&e.values, s->examples.items[x].args.items[k]);
      }
      e.argument = k;
      if (consider(s, e, detailed)) {
        return true;
      }
    }
    for (int c = 0; c < s->constants.len; c++) {
      const int constant = s->constants.items[c];
      Expression e = new_expression();
      e.text = av_format("%d", constant);
      for (int x = 0; x < s->examples.len; x++) {
        av_push(&e.values, constant);
      }
      e.constant = constant;
      if (consider(s, e, detailed)) {
        return true;
      }
    }
    return false;
  }
  for (int left_size = 1; left_size < size - 1; left_size += 2) {  // the sizes of the two parts add up to one less
    // Copies: the lists of this size's parts do not change, but the bank they point into grows.
    const AvInts lefts = av_ints_copy(&s->sized[left_size]);
    const AvInts rights = av_ints_copy(&s->sized[size - 1 - left_size]);
    for (int l = 0; l < lefts.len; l++) {
      for (int r = 0; r < rights.len; r++) {
        for (int o = 0; o < s->operators.len; o++) {
          if (s->tried == s->max_candidates) {
            s->capped = true;
            return false;
          }
          if (consider(s, combine(s, s->operators.items[o], lefts.items[l], rights.items[r]), detailed)) {
            return true;
          }
        }
      }
    }
  }
  return false;
}

// Grow expressions by size until one produces every wanted output. Returns its position in the
// bank, or -1 if the size limit or the limit on candidates is reached first.
static int search(Synthesiser *s, int max_size) {
  s->sized = AV_NEW(AvInts, max_size + 2);
  for (int size = 1; size <= max_size; size += 2) {  // a binary operator joins two odd sizes into an odd size
    const int row = av_grid_add_row(s->sizes, av_format("size %d", size));
    const int tried_before = s->tried;
    const int kept_before = s->bank.len;
    const bool found = grow(s, size, size <= s->detail_size);
    av_grid_set(s->sizes, row, 0, s->tried - tried_before);
    av_grid_set(s->sizes, row, 1, s->bank.len - kept_before);
    av_set(s->t, "tried", av_int(s->tried));
    av_set(s->t, "kept", av_int(s->bank.len));
    if (found) {
      return s->bank.len - 1;
    }
    if (s->capped) {
      av_note(s->t, av_format("Stopped at the limit of %d candidates, part of the way through size %d", s->tried,
                              size));
      return -1;
    }
    if (size == s->detail_size && size < max_size) {
      av_note(s->t, "Larger sizes are built the same way: from here on only their counts are shown");
    }
  }
  av_note(s->t, av_format("No expression of size %d or less fits the examples", max_size));
  return -1;
}

// Run a kept expression on inputs it was not built from.
static int value(const Synthesiser *s, int position, const AvInts *args) {
  const Expression *e = &s->bank.items[position];
  if (e->argument != -1) {
    return args->items[e->argument];
  }
  if (e->op[0] == '\0') {
    return e->constant;
  }
  const int a = value(s, e->left, args);
  const int b = value(s, e->right, args);
  return apply_op(e->op, a, b);
}

// Search for a program, then run it on the held-out examples.
static void synthesise(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Wanted");
  av_legend(t, "done", "Matches");
  av_legend(t, "path", "Found");
  av_legend(t, "frontier", "Wrong");
  Synthesiser *s = make_synthesiser(input, t);
  const Examples held_out = examples_of(av_get(input, "held_out"));
  AvStrs rows = labels(&s->names, &s->examples, "");
  const AvStrs held_rows = labels(&s->names, &held_out, "held out: ");
  for (int k = 0; k < held_rows.len; k++) {
    av_push(&rows, held_rows.items[k]);
  }
  static const char *const no_rows[] = {""};
  static const char *const check_columns[] = {"want", "got"};
  AvGrid *check = av_table(t, "examples", rows.len > 0 ? rows.items : no_rows, rows.len, check_columns, 2);
  Examples all = {0};
  for (int k = 0; k < s->examples.len; k++) av_push(&all, s->examples.items[k]);
  for (int k = 0; k < held_out.len; k++) av_push(&all, held_out.items[k]);
  for (int k = 0; k < all.len; k++) {
    av_grid_set(check, k, 0, all.items[k].want);
  }
  const int found = search(s, (int)av_get_int(input, "max_size"));
  av_set(t, "candidate", av_null());
  if (found == -1) {
    return;
  }
  Expression *program = &s->bank.items[found];
  if (program->row == -1) {
    show(s, program);
  }
  for (int k = 0; k < s->examples.len; k++) {
    av_grid_mark(s->table, program->row, k, "path");
  }
  av_note(t, av_format("%s gives the wanted output on every example, and nothing smaller does", program->text));
  int wrong = 0;
  for (int k = 0; k < all.len; k++) {
    const int got = value(s, found, &all.items[k].args);
    av_grid_set(check, k, 1, got);
    av_grid_mark(check, k, 1, got == all.items[k].want ? "done" : "frontier");
    if (got != all.items[k].want) {
      wrong++;
    }
  }
  if (wrong > 0) {
    av_note(t, av_format("But it is wrong on %d of the %d held-out examples: it fits what it was shown, and that was "
                         "not enough to pin the intended program down",
                         wrong, held_out.len));
  } else if (held_out.len > 0) {
    av_note(t, av_format("It is right on the %d held-out examples as well", held_out.len));
  }
}

static void run(const AvJson *input, AvTracer *t) { synthesise(input, t); }

ALGOVIZ_TOPIC("developer-tools/program-synthesis", run);
