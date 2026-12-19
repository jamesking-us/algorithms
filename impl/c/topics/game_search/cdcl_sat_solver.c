// Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
// each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
// straight back to the level where the new clause forces a value. With learning switched off it is plain
// chronological backtracking, for comparison.
#include <stdlib.h>

#include "algoviz/topic.h"

typedef AvInts Clause;
typedef AV_VEC(Clause) Clauses;

static const char *literal_text(int literal) {
  return literal > 0 ? av_format("x%d", literal) : av_format("¬x%d", -literal);
}

static const char *clause_text(const Clause *clause) {
  if (clause->len == 0) {
    return "the empty clause";
  }
  const char *text = "";
  for (int i = 0; i < clause->len; i++) {
    if (i > 0) {
      text = av_format("%s ∨ ", text);
    }
    text = av_format("%s%s", text, literal_text(clause->items[i]));
  }
  return text;
}

static bool contains(const Clause *clause, int literal) { return av_ints_contains(clause, literal); }

// The resolvent of two clauses on a variable that one has plainly and the other negated:
// every other literal of both, each once, the first clause's literals first.
static Clause resolve(const Clause *clause, const Clause *reason, int variable) {
  Clause result = {0};
  for (int i = 0; i < clause->len; i++) {
    if (abs(clause->items[i]) != variable) {
      av_push(&result, clause->items[i]);
    }
  }
  for (int i = 0; i < reason->len; i++) {
    const int literal = reason->items[i];
    if (abs(literal) != variable && !contains(&result, literal)) {
      av_push(&result, literal);
    }
  }
  return result;
}

static const char **variable_names(int variables) {
  const char **names = AV_NEW(const char *, variables);
  for (int v = 1; v <= variables; v++) {
    names[v - 1] = av_format("x%d", v);
  }
  return names;
}

// A formula over variables x1..xn: every clause must have at least one true literal.
//
// A literal is a variable number, negative for "not". The trail lists the literals made true, in order;
// each has a decision level (how many guesses were in force when it was made) and, unless it was a
// guess, a reason: the clause that forced it.
typedef struct {
  AvTracer *t;
  Clauses clauses;
  AvStrs names;  // c1, c2, ... for the formula's clauses and L1, L2, ... for learned ones
  AvGrid *table;
  AvSymbolStack *shown;
  int *value;  // +1 true, -1 false, 0 not yet decided
  int decisions;
  int conflicts;
  int *level_of;
  int *reason;  // the clause that forced the variable, -1 for a guess
  AvInts trail;
  AvInts level_start;  // the length of the trail when each guess was made
  AvInts flipped;      // without learning: whether a level's guess has been tried both ways
  int learned;
} Solver;

static const Clause *clause_at(const Solver *s, int c) { return &s->clauses.items[c]; }

static int clause_count(const Solver *s) { return s->clauses.len; }

// Append a clause to the formula and to the table: +1 or -1 where a variable occurs.
static int add_clause(Solver *s, const Clause *clause, const char *name) {
  const int row = av_grid_add_row(s->table, av_format("%s: %s", name, clause_text(clause)));
  for (int i = 0; i < clause->len; i++) {
    const int literal = clause->items[i];
    av_grid_set(s->table, row, abs(literal) - 1, literal > 0 ? 1 : -1);
  }
  av_push(&s->clauses, *clause);
  av_push(&s->names, name);
  return row;
}

static Solver *new_solver(int variables, const Clause *clauses, int count, AvTracer *t) {
  Solver *s = AV_NEW(Solver, 1);
  s->t = t;
  static const char *const no_rows[1] = {NULL};
  s->table = av_table(t, "clauses", no_rows, 0, variable_names(variables), variables);
  s->shown = av_symbol_stack(t, "trail");
  s->value = AV_NEW(int, variables + 1);
  s->level_of = AV_NEW(int, variables + 1);
  s->reason = AV_NEW(int, variables + 1);
  for (int v = 0; v <= variables; v++) s->reason[v] = -1;
  for (int c = 0; c < count; c++) {
    add_clause(s, &clauses[c], av_format("c%d", s->clauses.len + 1));
  }
  return s;
}

static int level(const Solver *s) { return s->level_start.len; }

static int level_of(const Solver *s, int literal) { return s->level_of[abs(literal)]; }

// +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
static int literal_value(const Solver *s, int literal) {
  const int v = s->value[abs(literal)];
  return literal > 0 ? v : -v;
}

// Make a literal true at the current level: a guess (reason -1), or forced by a clause.
static void assign(Solver *s, int literal, int reason) {
  const int v = abs(literal);
  s->value[v] = literal > 0 ? 1 : -1;
  s->level_of[v] = level(s);
  s->reason[v] = reason;
  av_push(&s->trail, literal);
  const char *why = reason == -1 ? "guess" : s->names.items[reason];
  av_symbol_stack_push(s->shown, av_format("%s @%d %s", literal_text(literal), level(s), why));
  for (int c = 0; c < clause_count(s); c++) {
    if (contains(clause_at(s, c), literal)) {
      av_grid_mark(s->table, c, v - 1, "done");
    } else if (contains(clause_at(s, c), -literal)) {
      av_grid_mark(s->table, c, v - 1, "visited");
    }
  }
}

// Take back every assignment made since the trail was `length` long.
static void undo_to(Solver *s, int length) {
  while (s->trail.len > length) {
    const int literal = av_last(&s->trail);
    s->trail.len--;
    const int v = abs(literal);
    av_symbol_stack_pop(s->shown);
    s->value[v] = 0;
    for (int c = 0; c < clause_count(s); c++) {
      if (contains(clause_at(s, c), literal) || contains(clause_at(s, c), -literal)) {
        av_grid_mark(s->table, c, v - 1, "idle");
      }
    }
  }
}

// Drop every decision level above `level`.
static void jump_back(Solver *s, int target) {
  if (target < level(s)) {
    undo_to(s, s->level_start.items[target]);
    s->level_start.len = target;
    s->flipped.len = target;
  }
  av_set(s->t, "level", av_int(level(s)));
}

static bool satisfied(const Solver *s, int c) {
  const Clause *clause = clause_at(s, c);
  for (int i = 0; i < clause->len; i++) {
    if (literal_value(s, clause->items[i]) > 0) {
      return true;
    }
  }
  return false;
}

// Make every forced assignment. Returns the number of a clause with every literal false, or -1.
static int propagate(Solver *s) {
  bool changed = true;
  while (changed) {
    changed = false;
    for (int c = 0; c < clause_count(s); c++) {
      if (satisfied(s, c)) {
        continue;
      }
      Clause left = {0};
      const Clause *clause = clause_at(s, c);
      for (int i = 0; i < clause->len; i++) {
        if (literal_value(s, clause->items[i]) == 0) {
          av_push(&left, clause->items[i]);
        }
      }
      if (left.len == 0) {
        return c;
      }
      if (left.len == 1) {
        // A unit clause: its last literal must be true, and the clause is the reason.
        assign(s, left.items[0], c);
        changed = true;
      }
    }
  }
  return -1;
}

// Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied.
static bool decide(Solver *s) {
  bool open = false;
  for (int c = 0; c < clause_count(s); c++) {
    if (!satisfied(s, c)) {
      open = true;
    }
  }
  if (!open) {
    return false;
  }
  int v = 1;
  while (s->value[v] != 0) {
    v++;
  }
  av_push(&s->level_start, s->trail.len);
  av_push(&s->flipped, 0);
  s->decisions++;
  av_set(s->t, "decisions", av_int(s->decisions));
  av_set(s->t, "level", av_int(level(s)));
  assign(s, v, -1);
  return true;
}

static int at_current_level(const Solver *s, const Clause *literals) {
  int count = 0;
  for (int i = 0; i < literals->len; i++) {
    if (level_of(s, literals->items[i]) == level(s)) {
      count++;
    }
  }
  return count;
}

// Work back from a conflict to a clause that the formula implies and that rules it out.
//
// Start from the clause with every literal false. While it has more than one literal from the
// current level, resolve it with the reason of the one assigned last. What is left has a single
// literal from the current level: the first unique implication point. At level 0 nothing was
// guessed, so the resolving goes on until no literal is left at all.
static Clause analyse(Solver *s, int conflict) {
  AvTracer *t = s->t;
  Clause result = *clause_at(s, conflict);
  av_set(t, "resolvent", av_str(clause_text(&result)));
  int position = s->trail.len - 1;
  const int keep = level(s) > 0 ? 1 : 0;
  while (at_current_level(s, &result) > keep) {
    while (!contains(&result, -s->trail.items[position])) {
      position--;
    }
    const int v = abs(s->trail.items[position]);
    const int because = s->reason[v];
    av_grid_mark(s->table, because, v - 1, "active");
    result = resolve(&result, clause_at(s, because), v);
    av_notef(t, "%s was forced by %s: resolving on x%d leaves %s", literal_text(s->trail.items[position]),
             s->names.items[because], v, clause_text(&result));
    av_set(t, "resolvent", av_str(clause_text(&result)));
    av_grid_mark(s->table, because, v - 1, "done");
  }
  return result;
}

// Add a learned clause, jump back to the deepest level of its other literals, and make its
// one literal from the conflict level true: the clause now forces it.
static void learn(Solver *s, const Clause *learned) {
  AvTracer *t = s->t;
  int asserting = 0;
  int back = 0;
  for (int i = 0; i < learned->len; i++) {
    const int literal = learned->items[i];
    if (level_of(s, literal) == level(s)) {
      asserting = literal;
    } else if (level_of(s, literal) > back) {
      back = level_of(s, literal);
    }
  }
  s->learned++;
  av_notef(t, "Learn L%d: %s. Jump back to level %d, where it forces %s", s->learned, clause_text(learned), back,
           literal_text(asserting));
  jump_back(s, back);
  const int row = add_clause(s, learned, av_format("L%d", s->learned));
  for (int i = 0; i < learned->len; i++) {
    if (learned->items[i] != asserting) {
      av_grid_mark(s->table, row, abs(learned->items[i]) - 1, "visited");
    }
  }
  av_set(t, "resolvent", av_null());
  assign(s, asserting, row);
}

// Without learning: return to the most recent guess not yet tried both ways and flip it.
// False if there is none left.
static bool backtrack(Solver *s) {
  while (level(s) > 0 && av_last(&s->flipped)) {
    jump_back(s, level(s) - 1);
  }
  if (level(s) == 0) {
    return false;
  }
  const int guess = s->trail.items[av_last(&s->level_start)];
  av_notef(s->t, "Take back the latest guess not yet tried both ways, x%d, and try it false", abs(guess));
  undo_to(s, av_last(&s->level_start));
  av_last(&s->flipped) = 1;
  av_set(s->t, "level", av_int(level(s)));
  assign(s, -guess, -1);
  return true;
}

// Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack.
static bool solve(Solver *s, bool learning) {
  AvTracer *t = s->t;
  av_set(t, "level", av_int(0));
  while (true) {
    const int conflict = propagate(s);
    if (conflict == -1) {
      if (!decide(s)) {
        return true;
      }
      continue;
    }
    s->conflicts++;
    av_set(t, "conflicts", av_int(s->conflicts));
    const Clause failed = *clause_at(s, conflict);
    for (int i = 0; i < failed.len; i++) {
      av_grid_mark(s->table, conflict, abs(failed.items[i]) - 1, "target");
    }
    av_notef(t, "Conflict: every literal of %s is false", s->names.items[conflict]);
    Clause learned = {0};
    if (learning) {
      learned = analyse(s, conflict);
    }
    for (int i = 0; i < failed.len; i++) {
      av_grid_mark(s->table, conflict, abs(failed.items[i]) - 1, "visited");
    }
    if (!learning) {
      if (!backtrack(s)) {
        return false;
      }
    } else if (learned.len == 0) {
      return false;
    } else {
      learn(s, &learned);
    }
  }
}

static const char *tally(const Solver *s) {
  const char *guesses = s->decisions == 1 ? "1 guess" : av_format("%d guesses", s->decisions);
  const char *clashes = s->conflicts == 1 ? "1 conflict" : av_format("%d conflicts", s->conflicts);
  return av_format("%s, %s", guesses, clashes);
}

// A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or NULL if there is none.
static const int *satisfiable(int variables, const Clause *clauses, int count, bool learning, AvTracer *t) {
  av_legend(t, "done", "True");
  av_legend(t, "visited", "False");
  av_legend(t, "target", "Conflict");
  av_legend(t, "active", "Resolved on");
  Solver *solver = new_solver(variables, clauses, count, t);
  if (solve(solver, learning)) {
    av_notef(t, "Satisfiable: every clause has a true literal (%s)", tally(solver));
    return solver->value + 1;
  }
  if (learning) {
    av_notef(t, "Resolving reached the empty clause, which nothing satisfies: unsatisfiable (%s)", tally(solver));
  } else {
    av_notef(t, "Unsatisfiable: every guess has failed both ways (%s)", tally(solver));
  }
  return NULL;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "clauses");
  const int count = av_len(given);
  Clause *clauses = AV_NEW(Clause, count);
  for (int c = 0; c < count; c++) {
    const AvJson *literals = av_at(given, c);
    for (int i = 0; i < av_len(literals); i++) {
      av_push(&clauses[c], (int)av_at_int(literals, i));
    }
  }
  satisfiable((int)av_get_int(input, "variables"), clauses, count, av_get_bool(input, "learning"), t);
}

ALGOVIZ_TOPIC("game-search/cdcl-sat-solver", run);
