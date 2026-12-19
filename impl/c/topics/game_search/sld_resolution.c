// Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
// each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
// and going back to the most recent untried clause whenever a goal cannot be resolved.
#include "algoviz/topic.h"

typedef AvStrs Atom;  // a predicate name followed by its arguments, each a constant or a variable
typedef AV_VEC(Atom) Atoms;
typedef Atoms Rule;  // a head followed by the atoms of its body

// Variables start with a capital letter, as in Prolog; anything else is a constant.
static bool is_variable(const char *term) { return term[0] >= 'A' && term[0] <= 'Z'; }

static const char *atom_text(const Atom *atom) {
  const char *text = av_format("%s(", atom->items[0]);
  for (int k = 1; k < atom->len; k++) {
    text = av_format("%s%s%s", text, k > 1 ? ", " : "", atom->items[k]);
  }
  return av_format("%s)", text);
}

static const char *atoms_text(const Atoms *atoms, int from) {
  const char *text = "";
  for (int k = from; k < atoms->len; k++) {
    text = av_format("%s%s%s", text, k > from ? ", " : "", atom_text(&atoms->items[k]));
  }
  return text;
}

static const char *clause_text(const Rule *clause) {
  if (clause->len == 1) {
    return av_format("%s.", atom_text(&clause->items[0]));
  }
  return av_format("%s :- %s.", atom_text(&clause->items[0]), atoms_text(clause, 1));
}

static AvStrs query_variables(const Atoms *query) {
  AvStrs variables = {0};
  for (int a = 0; a < query->len; a++) {
    const Atom *atom = &query->items[a];
    for (int k = 1; k < atom->len; k++) {
      const bool seen = av_strs_contains(&variables, atom->items[k]);
      if (is_variable(atom->items[k]) && !seen) {
        av_push(&variables, atom->items[k]);
      }
    }
  }
  return variables;
}

// A program, a substitution built up by unification, and the trail that lets it be undone.
typedef struct {
  const Rule *program;
  int program_size;
  int depth_limit;
  int step_limit;
  AvTracer *t;
  AvStrs bound;     // the variables bound so far, in order, so that binding can be undone
  AvStrs bound_to;  // what each of them stands for
  AvStrs variables;
  int *uses;
  AvGrid *clauses;
  AvSymbolStack *pending;  // the goals still to prove, the next one on top
  int steps;               // clause heads tried against a goal
  const char *stopped;     // why the search was cut short, if it was ("" if not)
  int answers;
  AvSymbolStack *trail;
  AvGrid *found;
} Resolution;

static Resolution *new_resolution(const Rule *program, int program_size, const Atoms *query, int depth_limit,
                                  int step_limit, AvTracer *t) {
  Resolution *r = AV_NEW(Resolution, 1);
  r->program = program;
  r->program_size = program_size;
  r->depth_limit = depth_limit;
  r->step_limit = step_limit;
  r->t = t;
  r->variables = query_variables(query);
  r->uses = AV_NEW(int, program_size);
  const char **labels = AV_NEW(const char *, program_size);
  for (int k = 0; k < program_size; k++) {
    labels[k] = av_format("%d: %s", k + 1, clause_text(&program[k]));
  }
  const char *used[] = {"used"};
  r->clauses = av_table(t, "program", labels, program_size, used, 1);
  r->pending = av_symbol_stack(t, "goals");
  r->stopped = "";
  r->trail = av_symbol_stack(t, "bindings");
  static const char *const no_rows[1] = {NULL};
  const char *proved[] = {"proved"};
  if (r->variables.len == 0) {
    r->found = av_table(t, "answers", no_rows, 0, proved, 1);
  } else {
    r->found = av_table(t, "answers", no_rows, 0, r->variables.items, r->variables.len);
  }
  return r;
}

// Follow the substitution from a variable to what it stands for now.
static const char *walk(const Resolution *r, const char *term) {
  int found = av_strs_index(&r->bound, term);
  while (found != -1) {
    term = r->bound_to.items[found];
    found = av_strs_index(&r->bound, term);
  }
  return term;
}

// An atom with the substitution applied to its arguments.
static Atom resolved(const Resolution *r, const Atom *atom) {
  Atom result = {0};
  av_push(&result, atom->items[0]);
  for (int k = 1; k < atom->len; k++) {
    av_push(&result, walk(r, atom->items[k]));
  }
  return result;
}

static void bind_variable(Resolution *r, const char *variable, const char *term) {
  av_push(&r->bound, variable);
  av_push(&r->bound_to, term);
  av_symbol_stack_push(r->trail, av_format("%s = %s", variable, term));
}

// Forget every binding made since `length` variables were bound.
static void undo(Resolution *r, int length) {
  while (r->bound.len > length) {
    r->bound.len--;
    r->bound_to.len--;
    av_symbol_stack_pop(r->trail);
  }
}

// Make a goal and a clause head equal by binding variables, if that is possible.
// Bindings made before a mismatch is found are left for the caller to undo.
static bool unify(Resolution *r, const Atom *goal, const Atom *head) {
  if (strcmp(goal->items[0], head->items[0]) != 0 || goal->len != head->len) {
    return false;
  }
  for (int k = 1; k < goal->len; k++) {
    const char *a = walk(r, goal->items[k]);
    const char *b = walk(r, head->items[k]);
    if (strcmp(a, b) == 0) {
      continue;
    }
    if (is_variable(b)) {
      bind_variable(r, b, a);
    } else if (is_variable(a)) {
      bind_variable(r, a, b);
    } else {
      return false;  // two different constants
    }
  }
  return true;
}

// A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
// X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name.
static Rule renamed(const Rule *clause, int depth) {
  Rule fresh = {0};
  for (int a = 0; a < clause->len; a++) {
    const Atom *atom = &clause->items[a];
    Atom copy = {0};
    av_push(&copy, atom->items[0]);
    for (int k = 1; k < atom->len; k++) {
      av_push(&copy, is_variable(atom->items[k]) ? av_format("%s%d", atom->items[k], depth) : atom->items[k]);
    }
    av_push(&fresh, copy);
  }
  return fresh;
}

static void record_answer(Resolution *r) {
  r->answers++;
  const int row = av_grid_add_row(r->found, av_format("answer %d", r->answers));
  if (r->variables.len == 0) {
    av_grid_set_text(r->found, row, 0, "yes");
    av_note(r->t, "Nothing is left to prove: the query holds. Go back for other proofs");
    return;
  }
  const char *shown = "";
  for (int k = 0; k < r->variables.len; k++) {
    const char *value = walk(r, r->variables.items[k]);
    av_grid_set_text(r->found, row, k, value);
    shown = av_format("%s%s%s = %s", shown, k > 0 ? ", " : "", r->variables.items[k], value);
  }
  av_notef(r->t, "Nothing is left to prove: %s. Go back for more answers", shown);
}

// Prove the goals in order, depth first, recording an answer each time none are left.
// The stack on screen holds the same goals, the first of them on top.
static void solve(Resolution *r, const Atoms *goals, int depth) {
  AvTracer *t = r->t;
  if (goals->len == 0) {
    record_answer(r);
    return;
  }
  const Atom goal = resolved(r, &goals->items[0]);
  av_symbol_stack_pop(r->pending);
  av_set(t, "goal", av_str(atom_text(&goal)));
  if (depth > r->depth_limit) {
    r->stopped = av_format("Stopped %d goals deep: %s keeps calling itself with nothing new known. Prolog would go on "
                           "until it ran out of memory",
                           depth, goal.items[0]);
    return;
  }
  for (int k = 0; k < r->program_size; k++) {
    const Rule *clause = &r->program[k];
    if (strcmp(clause->items[0].items[0], goal.items[0]) != 0 || clause->items[0].len != goal.len) {
      continue;  // another predicate: Prolog's index never looks at it
    }
    if (r->steps >= r->step_limit) {
      r->stopped = av_format("Stopped after %d resolution steps", r->steps);
      return;
    }
    r->steps++;
    const Rule fresh = renamed(clause, depth);
    const int mark = r->bound.len;
    av_grid_get(r->clauses, k, 0);
    if (unify(r, &goal, &fresh.items[0])) {
      r->uses[k]++;
      av_grid_set(r->clauses, k, 0, r->uses[k]);
      // The goal is replaced by the clause's body, with what is known so far filled in.
      Atoms body = {0};
      for (int at = 1; at < fresh.len; at++) {
        av_push(&body, resolved(r, &fresh.items[at]));
      }
      for (int at = body.len; at > 0; at--) {
        av_symbol_stack_push(r->pending, atom_text(&body.items[at - 1]));
      }
      Atoms rest = {0};
      for (int at = 0; at < body.len; at++) av_push(&rest, body.items[at]);
      for (int at = 1; at < goals->len; at++) av_push(&rest, goals->items[at]);
      solve(r, &rest, depth + 1);
      if (r->stopped[0] != '\0') {
        return;
      }
      // Back here for another way to prove the goal: take the body off again.
      for (int at = 0; at < body.len; at++) {
        av_symbol_stack_pop(r->pending);
      }
      av_set(t, "goal", av_str(atom_text(&goal)));
    }
    undo(r, mark);
  }
  // No clause is left for this goal: put it back and fail back to the choice made before it.
  av_notef(t, "No clause is left for %s: go back to the choice before it", atom_text(&goal));
  av_symbol_stack_push(r->pending, atom_text(&goals->items[0]));
}

static Atom read_atom(const AvJson *json) {
  Atom terms = {0};
  for (int k = 0; k < av_len(json); k++) {
    av_push(&terms, av_at_str(json, k));
  }
  return terms;
}

// Run a query: its answers go to the table, and the last note says how the search ended.
static void answer(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "program");
  const int program_size = av_len(given);
  Rule *program = AV_NEW(Rule, program_size);
  for (int c = 0; c < program_size; c++) {
    const AvJson *clause = av_at(given, c);
    for (int a = 0; a < av_len(clause); a++) {
      av_push(&program[c], read_atom(av_at(clause, a)));
    }
  }
  Atoms query = {0};
  const AvJson *atoms = av_get(input, "query");
  for (int a = 0; a < av_len(atoms); a++) {
    av_push(&query, read_atom(av_at(atoms, a)));
  }
  Resolution *search = new_resolution(program, program_size, &query, (int)av_get_int(input, "depth_limit"),
                                      (int)av_get_int(input, "step_limit"), t);
  av_notef(t, "Query: %s?", atoms_text(&query, 0));
  for (int at = query.len; at > 0; at--) {
    av_symbol_stack_push(search->pending, atom_text(&query.items[at - 1]));
  }
  solve(search, &query, 1);
  if (search->stopped[0] == '\0') {
    av_set(t, "goal", av_null());
  }
  av_set(t, "steps", av_int(search->steps));
  if (search->stopped[0] != '\0') {
    av_note(t, search->stopped);
  } else if (search->answers == 0) {
    av_note(t, "Every clause has been tried and none led to a proof: the answer is no");
  } else {
    av_notef(t, "No clause is left to try: %d%s in all", search->answers, search->answers == 1 ? " answer" : " answers");
  }
}

static void run(const AvJson *input, AvTracer *t) { answer(input, t); }

ALGOVIZ_TOPIC("game-search/sld-resolution", run);
