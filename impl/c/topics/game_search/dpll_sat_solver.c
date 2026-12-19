// DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.
#include <stdlib.h>

#include "algoviz/topic.h"

typedef struct {
  const int *literals;
  int len;
} Clause;

static const char *literal_text(int literal) {
  return literal > 0 ? av_format("x%d", literal) : av_format("¬x%d", -literal);
}

static const char *clause_text(const Clause *clause) {
  const char *text = "";
  for (int i = 0; i < clause->len; i++) {
    if (i > 0) {
      text = av_format("%s ∨ ", text);
    }
    text = av_format("%s%s", text, literal_text(clause->literals[i]));
  }
  return text;
}

static const char **variable_names(int variables) {
  const char **names = AV_NEW(const char *, variables);
  for (int v = 1; v <= variables; v++) {
    names[v - 1] = av_format("x%d", v);
  }
  return names;
}

// The table of clauses: a row for every clause and a column for every variable, holding +1 or -1
// where the variable occurs.
static AvJson *clause_table(int variables, const Clause *clauses, int count) {
  AvJson *spec = av_json_object();
  AvJson *rows = av_json_put(spec, "values", av_json(av_json_array()));
  const char **labels = AV_NEW(const char *, count);
  for (int c = 0; c < count; c++) {
    int *cells = AV_NEW(int, variables);  // 0: the variable does not occur
    for (int i = 0; i < clauses[c].len; i++) {
      const int literal = clauses[c].literals[i];
      cells[abs(literal) - 1] = literal > 0 ? 1 : -1;
    }
    AvJson *row = av_json_push(rows, av_json(av_json_array()));
    for (int v = 0; v < variables; v++) {
      av_json_push(row, cells[v] == 0 ? av_null() : av_int(cells[v]));
    }
    labels[c] = clause_text(&clauses[c]);
  }
  av_json_put(spec, "row_labels", av_str_list(labels, count));
  av_json_put(spec, "col_labels", av_str_list(variable_names(variables), variables));
  return spec;
}

// A formula over variables x1..xn: every clause must have at least one true literal.
// A literal is a variable number, negative for "not".
typedef struct {
  int variables;
  const Clause *clauses;
  int clause_count;
  AvTracer *t;
  AvInts *occurs;  // the clauses each variable is in
  AvGrid *table;
  AvGrid *assignment;
  AvStack *trail;
  int *value;  // +1 true, -1 false, 0 not yet decided
  int decisions;
  int conflicts;
} Dpll;

static Dpll new_dpll(int variables, const Clause *clauses, int count, AvTracer *t) {
  Dpll d = {variables, clauses, count, t, AV_NEW(AvInts, variables + 1), NULL, NULL, NULL, NULL, 0, 0};
  d.table = av_grid(t, "clauses", clause_table(variables, clauses, count));
  const char *rows[] = {"value"};
  d.assignment = av_table(t, "assignment", rows, 1, variable_names(variables), variables);
  d.trail = av_stack(t, "trail", NULL);
  d.value = AV_NEW(int, variables + 1);
  for (int c = 0; c < count; c++) {
    for (int i = 0; i < clauses[c].len; i++) {
      av_push(&d.occurs[abs(clauses[c].literals[i])], c);
    }
  }
  return d;
}

// +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
static int literal_value(const Dpll *d, int literal) {
  const int v = d->value[abs(literal)];
  return literal > 0 ? v : -v;
}

// The literal of variable v in clause c.
static int sign_in(const Dpll *d, int c, int v) {
  for (int i = 0; i < d->clauses[c].len; i++) {
    const int literal = d->clauses[c].literals[i];
    if (abs(literal) == v) {
      return literal;
    }
  }
  return 0;
}

// Make a literal true: a guess, or forced by the clauses.
static void assign(Dpll *d, int literal, bool decision) {
  const int v = abs(literal);
  d->value[v] = literal > 0 ? 1 : -1;
  av_stack_push(d->trail, literal);
  av_grid_set(d->assignment, 0, v - 1, literal > 0 ? 1 : 0);
  av_grid_mark(d->assignment, 0, v - 1, decision ? "pivot" : "path");
  for (int k = 0; k < d->occurs[v].len; k++) {
    const int c = d->occurs[v].items[k];
    av_grid_mark(d->table, c, v - 1, literal_value(d, sign_in(d, c, v)) > 0 ? "done" : "rejected");
  }
}

// Take back every assignment made since the trail was `depth` long.
static void undo(Dpll *d, int depth) {
  while (av_stack_size(d->trail) > depth) {
    const int v = abs(av_stack_pop(d->trail));
    d->value[v] = 0;
    av_grid_clear(d->assignment, 0, v - 1);
    av_grid_mark(d->assignment, 0, v - 1, "idle");
    for (int k = 0; k < d->occurs[v].len; k++) {
      av_grid_mark(d->table, d->occurs[v].items[k], v - 1, "idle");
    }
  }
}

static bool satisfied(const Dpll *d, int c) {
  for (int i = 0; i < d->clauses[c].len; i++) {
    if (literal_value(d, d->clauses[c].literals[i]) > 0) {
      return true;
    }
  }
  return false;
}

// The literals of a clause whose variables are undecided.
static AvInts open_literals(const Dpll *d, int c) {
  AvInts left = {0};
  for (int i = 0; i < d->clauses[c].len; i++) {
    const int literal = d->clauses[c].literals[i];
    if (literal_value(d, literal) == 0) {
      av_push(&left, literal);
    }
  }
  return left;
}

// Make every forced assignment. Returns false if some clause can no longer be satisfied.
static bool propagate(Dpll *d) {
  AvTracer *t = d->t;
  while (true) {
    bool forced = false;
    for (int c = 0; c < d->clause_count; c++) {
      if (satisfied(d, c)) {
        continue;
      }
      const AvInts left = open_literals(d, c);
      if (left.len == 0) {
        d->conflicts++;
        av_set(t, "conflicts", av_int(d->conflicts));
        av_notef(t, "Every literal of %s is false: a conflict", clause_text(&d->clauses[c]));
        return false;
      }
      if (left.len == 1) {
        // A unit clause: its last literal must be true.
        av_grid_mark(d->table, c, abs(left.items[0]) - 1, "active");
        av_notef(t, "Only %s is left in %s: it must be true", literal_text(left.items[0]),
                 clause_text(&d->clauses[c]));
        assign(d, left.items[0], false);
        forced = true;
        break;
      }
    }
    if (forced) {
      continue;
    }
    // A pure literal: a variable that occurs with only one sign in the clauses still open.
    for (int v = 1; v <= d->variables; v++) {
      if (d->value[v] != 0) {
        continue;
      }
      int signs = 0;  // bit 1: occurs positive, bit 2: occurs negative
      for (int k = 0; k < d->occurs[v].len; k++) {
        const int c = d->occurs[v].items[k];
        if (!satisfied(d, c)) {
          signs |= sign_in(d, c, v) > 0 ? 1 : 2;
        }
      }
      if (signs == 1 || signs == 2) {
        const int literal = signs == 1 ? v : -v;
        av_notef(t, "x%d occurs only as %s in the open clauses: make it true", v, literal_text(literal));
        assign(d, literal, false);
        forced = true;
        break;
      }
    }
    if (!forced) {
      return true;
    }
  }
}

// Propagate, then guess a variable both ways in turn, backtracking from conflicts.
static bool solve(Dpll *d) {
  AvTracer *t = d->t;
  if (!propagate(d)) {
    return false;
  }
  int undecided = 0;
  for (int c = 0; c < d->clause_count; c++) {
    if (!satisfied(d, c)) {
      undecided = abs(open_literals(d, c).items[0]);  // a variable of the first open clause
      break;
    }
  }
  if (undecided == 0) {
    return true;  // every clause is satisfied
  }
  const int literals[2] = {undecided, -undecided};
  for (int k = 0; k < 2; k++) {
    const int literal = literals[k];
    const int depth = av_stack_size(d->trail);
    d->decisions++;
    av_set(t, "decisions", av_int(d->decisions));
    av_notef(t, "Guess x%d = %s", undecided, literal > 0 ? "true" : "false");
    assign(d, literal, true);
    if (solve(d)) {
      return true;
    }
    undo(d, depth);
  }
  return false;
}

static const char *tally(int decisions, int conflicts) {
  const char *guesses = decisions == 1 ? "1 guess" : av_format("%d guesses", decisions);
  const char *clashes = conflicts == 1 ? "1 conflict" : av_format("%d conflicts", conflicts);
  return av_format("%s, %s", guesses, clashes);
}

// A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or NULL if there is none.
static const int *satisfiable(int variables, const Clause *clauses, int count, AvTracer *t) {
  av_legend(t, "pivot", "Guess");
  av_legend(t, "path", "Forced");
  av_legend(t, "done", "True");
  av_legend(t, "rejected", "False");
  Dpll dpll = new_dpll(variables, clauses, count, t);
  if (!solve(&dpll)) {
    av_notef(t, "Unsatisfiable: every guess ends in a conflict (%s)", tally(dpll.decisions, dpll.conflicts));
    return NULL;
  }
  av_notef(t, "Satisfiable: every clause has a true literal (%s)", tally(dpll.decisions, dpll.conflicts));
  return dpll.value + 1;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "clauses");
  const int count = av_len(given);
  Clause *clauses = AV_NEW(Clause, count);
  for (int c = 0; c < count; c++) {
    clauses[c] = (Clause){av_as_ints(av_at(given, c)), av_len(av_at(given, c))};
  }
  satisfiable((int)av_get_int(input, "variables"), clauses, count, t);
}

ALGOVIZ_TOPIC("game-search/dpll-sat-solver", run);
