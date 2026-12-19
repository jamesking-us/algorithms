// Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
// applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.
#include "algoviz/topic.h"

// relation(term, ...). A term is the number of a constant, or -1 - v for variable number v.
typedef struct {
  int relation;
  AvInts terms;
} Atom;
typedef AV_VEC(Atom) Atoms;

// head :- body. Every variable of the head also appears in the body.
typedef struct {
  Atom head;
  Atoms body;
  int variables;
} Rule;
typedef AV_VEC(Rule) Rules;

// A fact is the constants of one tuple; a fact list holds the tuples of one relation.
typedef AvInts Fact;
typedef AV_VEC(Fact) FactList;
typedef AV_VEC(AvInts) Bindings;

static bool same_fact(const Fact *a, const Fact *b) {
  return a->len == b->len && (a->len == 0 || memcmp(a->items, b->items, sizeof(int) * (size_t)a->len) == 0);
}

static bool contains(const FactList *facts, const Fact *fact) {
  for (int k = 0; k < facts->len; k++) {
    if (same_fact(&facts->items[k], fact)) {
      return true;
    }
  }
  return false;
}

// relation(term, ...) as text.
static const char *text(const AvJson *source) {
  const char *terms = "";
  for (int k = 1; k < av_len(source); k++) {
    terms = av_format("%s%s%s", terms, k == 1 ? "" : ", ", av_at_str(source, k));
  }
  return av_format("%s(%s)", av_at_str(source, 0), terms);
}

// Facts and rules about the functions of a call graph.
//
// Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v). facts[r]
// lists the tuples of relation r in the order they were added; a relation is derived if it is the
// head of some rule. Derived relations with two columns are shown as tables, those with one column
// as marks on the nodes.
typedef struct {
  AvGraph *graph;
  AvTracer *t;
  int n;
  AvStrs relations;
  AvInts arity;
  AV_VEC(FactList) base;  // the facts given, by relation
  int edge_relation;
  Rules rules;
  AvStrs query_names;  // the variables of the query
  Atom query;
  AvInts table_of;  // the table that shows each relation, or -1
  AV_VEC(AvGrid *) tables;
  FactList *facts;
  int rounds_shown;
  AvStrs rule_text;
  AvGrid *firings;
} Engine;

static int relation(Engine *e, const char *name, int arity) {
  int r = av_strs_index(&e->relations, name);
  if (r < 0) {
    av_push(&e->relations, name);
    av_push(&e->arity, arity);
    av_push(&e->base, (FactList){0});
    r = e->relations.len - 1;
  }
  if (e->arity.items[r] != arity) {
    av_fail("%s is used with %d and with %d terms", name, arity, e->arity.items[r]);
  }
  return r;
}

static int constant(const Engine *e, const char *name) {
  for (int u = 0; u < e->n; u++) {
    if (strcmp(av_graph_label(e->graph, u), name) == 0) {
      return u;
    }
  }
  av_fail("%s is not a function of the graph", name);
}

// An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable.
static Atom atom(Engine *e, const AvJson *source, AvStrs *names) {
  AvInts terms = {0};
  for (int k = 1; k < av_len(source); k++) {
    const char *term = av_at_str(source, k);
    if (term[0] >= 'A' && term[0] <= 'Z') {
      if (!av_strs_contains(names, term)) {
        av_push(names, term);
      }
      av_push(&terms, -1 - av_strs_index(names, term));
    } else {
      av_push(&terms, constant(e, term));
    }
  }
  return (Atom){relation(e, av_at_str(source, 0), av_len(source) - 1), terms};
}

// Read the facts, the rules and the query, show the given facts about single functions, and make a
// table for every derived relation between two functions and one for the counts of rule firings.
static AvGrid *read_program(Engine *e, const AvJson *input) {
  e->edge_relation = relation(e, av_get_str(input, "edge_relation"), 2);
  for (int k = 0; k < av_graph_edge_count(e->graph); k++) {
    const AvEdge edge = av_graph_edge(e->graph, k);
    Fact fact = {0};
    av_push(&fact, edge.u);
    av_push(&fact, edge.v);
    if (!contains(&e->base.items[e->edge_relation], &fact)) {
      av_push(&e->base.items[e->edge_relation], fact);
    }
  }
  const AvJson *facts = av_get(input, "facts");
  for (int i = 0; i < av_len(facts); i++) {
    const AvJson *fact = av_at(facts, i);
    const int r = relation(e, av_at_str(fact, 0), av_len(fact) - 1);
    Fact constants = {0};
    for (int k = 1; k < av_len(fact); k++) {
      av_push(&constants, constant(e, av_at_str(fact, k)));
    }
    if (!contains(&e->base.items[r], &constants)) {  // a relation is a set: a fact given twice counts once
      av_push(&e->base.items[r], constants);
    }
  }
  const AvJson *rules = av_get(input, "rules");
  for (int i = 0; i < av_len(rules); i++) {
    const AvJson *spec = av_at(rules, i);
    AvStrs names = {0};
    Atoms body = {0};
    const char *parts = "";
    const AvJson *body_spec = av_get(spec, "body");
    for (int k = 0; k < av_len(body_spec); k++) {
      const Atom part = atom(e, av_at(body_spec, k), &names);
      av_push(&body, part);
      parts = av_format("%s%s%s", parts, parts[0] == '\0' ? "" : ", ", text(av_at(body_spec, k)));
    }
    const int bound = names.len;
    const Atom head = atom(e, av_get(spec, "head"), &names);
    if (names.len > bound) {
      av_fail("a variable of the head must appear in the body");
    }
    av_push(&e->rules, (Rule){head, body, names.len});
    av_push(&e->rule_text, av_format("%s :- %s", text(av_get(spec, "head")), parts));
  }
  e->query = atom(e, av_get(input, "query"), &e->query_names);
  bool *derived = AV_NEW(bool, e->relations.len + 1);
  for (int k = 0; k < e->rules.len; k++) {
    derived[e->rules.items[k].head.relation] = true;
  }
  const char **labels = AV_NEW(const char *, e->n + 1);
  for (int u = 0; u < e->n; u++) {
    labels[u] = av_graph_label(e->graph, u);
  }
  for (int r = 0; r < e->relations.len; r++) {
    av_push(&e->table_of, -1);
  }
  for (int r = 0; r < e->relations.len; r++) {
    if (derived[r] && e->arity.items[r] == 2) {
      e->table_of.items[r] = e->tables.len;
      AvGrid *table = av_table(e->t, e->relations.items[r], labels, e->n, labels, e->n);
      av_push(&e->tables, table);
    }
    if (!derived[r] && e->arity.items[r] == 1) {
      for (int k = 0; k < e->base.items[r].len; k++) {
        av_graph_mark_node(e->graph, e->base.items[r].items[k].items[0], "target");
      }
    }
  }
  const AvJson *methods = av_get(input, "methods");
  static const char *const no_rows[] = {""};
  return av_table(e->t, "rule firings", no_rows, 0, av_as_strs(methods), av_len(methods));
}

static void new_engine(Engine *e, AvGraph *graph, const AvJson *input, AvTracer *t) {
  *e = (Engine){0};
  e->graph = graph;
  e->t = t;
  e->n = av_graph_size(graph);
  e->firings = read_program(e, input);
}

typedef struct {
  int from;
  int to;
} Range;

// Every way to satisfy the body of a rule, as the values of its variables. Body atom k may only use
// the facts of its relation numbered ranges[k].from up to ranges[k].to.
static Bindings matches(const Engine *e, const Rule *rule, const Range *ranges) {
  Bindings partial = {0};
  AvInts start = {0};
  for (int v = 0; v < rule->variables; v++) {
    av_push(&start, -1);
  }
  av_push(&partial, start);
  for (int k = 0; k < rule->body.len; k++) {
    const Atom *a = &rule->body.items[k];
    Bindings extended = {0};
    for (int b = 0; b < partial.len; b++) {
      const AvInts binding = partial.items[b];
      for (int index = ranges[k].from; index < ranges[k].to; index++) {
        const Fact *fact = &e->facts[a->relation].items[index];
        AvInts values = av_ints_copy(&binding);
        bool fits = true;
        for (int position = 0; position < fact->len && fits; position++) {
          const int term = a->terms.items[position];
          if (term >= 0) {
            fits = term == fact->items[position];
          } else if (values.items[-1 - term] == -1) {
            values.items[-1 - term] = fact->items[position];
          } else {
            fits = values.items[-1 - term] == fact->items[position];
          }
        }
        if (fits) {
          av_push(&extended, values);
        }
      }
    }
    partial = extended;
  }
  return partial;
}

// The constants an atom stands for once its variables have values.
static Fact ground(const Atom *a, const AvInts *values) {
  Fact fact = {0};
  for (int k = 0; k < a->terms.len; k++) {
    const int term = a->terms.items[k];
    av_push(&fact, term >= 0 ? term : values->items[-1 - term]);
  }
  return fact;
}

// One firing: the body is satisfied, so the head follows. It is new only if it is neither a known
// fact nor already derived in this round.
static void fire(Engine *e, const Rule *rule, const AvInts *values, int round, FactList *fresh, bool again) {
  for (int k = 0; k < rule->body.len; k++) {
    const Atom *a = &rule->body.items[k];
    if (a->relation == e->edge_relation) {
      const Fact edge = ground(a, values);
      av_graph_inspect(e->graph, edge.items[0], edge.items[1]);
      break;
    }
  }
  const int r = rule->head.relation;
  const Fact fact = ground(&rule->head, values);
  const int table = e->table_of.items[r];
  if (contains(&e->facts[r], &fact) || contains(&fresh[r], &fact)) {
    if (table != -1) {
      av_grid_get(e->tables.items[table], fact.items[0], fact.items[1]);  // derived before: this firing was wasted work
    }
    return;
  }
  av_push(&fresh[r], fact);
  if (table != -1) {
    if (again) {
      av_grid_mark(e->tables.items[table], fact.items[0], fact.items[1], "done");
    } else {
      av_grid_set(e->tables.items[table], fact.items[0], fact.items[1], round);
    }
  } else if (e->arity.items[r] == 1) {
    av_graph_mark_node(e->graph, fact.items[0], "frontier");
  }
}

// Write the number of firings of a round into the table of counts.
static void record(Engine *e, int round, int column, int count) {
  if (round > e->rounds_shown) {
    av_grid_add_row(e->firings, av_format("round %d", round));
    e->rounds_shown = round;
  }
  av_grid_set(e->firings, round - 1, column, count);
}

// Apply the rules round after round until a round derives nothing new. Returns the number of rule
// firings.
//
// Naive: every body atom ranges over all facts known at the start of the round. Semi-naive: a rule
// is run once for each body atom, with that atom restricted to the facts derived in the round
// before, the atoms before it over all facts and the atoms after it over the older facts only, so
// that no combination of facts is ever joined twice.
static int evaluate(Engine *e, bool semi_naive, int column) {
  const int nrel = e->relations.len;
  e->facts = AV_NEW(FactList, nrel + 1);
  for (int r = 0; r < nrel; r++) {
    for (int k = 0; k < e->base.items[r].len; k++) {
      av_push(&e->facts[r], e->base.items[r].items[k]);
    }
  }
  int *old = AV_NEW(int, nrel + 1);  // facts numbered below old[r] were known before the last round
  int total = 0;
  int round = 0;
  for (;;) {
    round++;
    av_set(e->t, "round", av_int(round));
    int *known = AV_NEW(int, nrel + 1);
    for (int r = 0; r < nrel; r++) {
      known[r] = e->facts[r].len;
    }
    FactList *fresh = AV_NEW(FactList, nrel + 1);
    int count = 0;
    for (int i = 0; i < e->rules.len; i++) {
      const Rule *rule = &e->rules.items[i];
      const int atoms = rule->body.len;
      Range *ranges = AV_NEW(Range, atoms + 1);
      if (!semi_naive) {
        for (int k = 0; k < atoms; k++) {
          ranges[k] = (Range){0, known[rule->body.items[k].relation]};
        }
        const Bindings found = matches(e, rule, ranges);
        for (int m = 0; m < found.len; m++) {
          count++;
          fire(e, rule, &found.items[m], round, fresh, column > 0);
        }
        continue;
      }
      for (int fresh_atom = 0; fresh_atom < atoms; fresh_atom++) {
        for (int k = 0; k < atoms; k++) {
          const int r = rule->body.items[k].relation;
          if (k < fresh_atom) {
            ranges[k] = (Range){0, known[r]};
          } else if (k == fresh_atom) {
            ranges[k] = (Range){old[r], known[r]};
          } else {
            ranges[k] = (Range){0, old[r]};
          }
        }
        const Bindings found = matches(e, rule, ranges);
        for (int m = 0; m < found.len; m++) {
          count++;
          fire(e, rule, &found.items[m], round, fresh, column > 0);
        }
      }
    }
    record(e, round, column, count);
    total += count;
    int added = 0;
    for (int r = 0; r < nrel; r++) {
      old[r] = known[r];
      for (int k = 0; k < fresh[r].len; k++) {
        av_push(&e->facts[r], fresh[r].items[k]);
      }
      added += fresh[r].len;
    }
    if (added == 0) {
      break;
    }
  }
  av_set(e->t, "round", av_null());
  return total;
}

// The facts that fit the query, as the values of its variables.
static AvStrs answer(Engine *e) {
  AvStrs answers = {0};
  const FactList *facts = &e->facts[e->query.relation];
  for (int f = 0; f < facts->len; f++) {
    const Fact *fact = &facts->items[f];
    const int nvalues = e->query_names.len;
    int *values = AV_NEW(int, nvalues + 1);
    for (int k = 0; k < nvalues; k++) {
      values[k] = -1;
    }
    bool fits = true;
    for (int position = 0; position < fact->len; position++) {
      const int term = e->query.terms.items[position];
      if (term >= 0) {
        fits = fits && term == fact->items[position];
      } else if (values[-1 - term] == -1) {
        values[-1 - term] = fact->items[position];
      } else {
        fits = fits && values[-1 - term] == fact->items[position];
      }
    }
    if (!fits) {
      continue;
    }
    if (e->table_of.items[e->query.relation] != -1) {
      av_grid_mark(e->tables.items[e->table_of.items[e->query.relation]], fact->items[0], fact->items[1], "path");
    }
    if (nvalues > 0) {
      av_graph_mark_node(e->graph, values[0], "path");
    }
    const char *names = "";
    for (int k = 0; k < nvalues; k++) {
      names = av_format("%s%s%s", names, k == 0 ? "" : " ", av_graph_label(e->graph, values[k]));
    }
    av_push(&answers, names);
  }
  return answers;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Derived fact about the function");
  av_legend(t, "done", "Derived again by the second method");
  av_legend(t, "path", "Answers the query");
  AvGraph *graph = av_graph(t, "functions", av_get(input, "functions"), NULL);
  Engine *engine = AV_NEW(Engine, 1);
  new_engine(engine, graph, input, t);
  const AvJson *facts = av_get(input, "facts");
  for (int k = 0; k < av_len(facts); k++) {
    const AvJson *fact = av_at(facts, k);
    if (av_len(fact) == 2) {
      av_legend(t, "target", av_format("%s (given)", av_at_str(fact, 0)));
      break;
    }
  }
  for (int k = 0; k < engine->rule_text.len; k++) {
    av_set(t, av_format("rule %d", k + 1), av_str(engine->rule_text.items[k]));
  }
  const AvJson *method_list = av_get(input, "methods");
  const int nmethods = av_len(method_list);
  int *totals = AV_NEW(int, nmethods + 1);
  for (int column = 0; column < nmethods; column++) {
    const char *method = av_at_str(method_list, column);
    if (column > 0) {
      av_notef(t, "The same facts and rules again, this time %s: a cell is marked when its fact is derived", method);
    }
    totals[column] = evaluate(engine, strcmp(method, "semi-naive") == 0, column);
  }
  const int row = av_grid_add_row(engine->firings, "total");
  for (int column = 0; column < nmethods; column++) {
    av_grid_set(engine->firings, row, column, totals[column]);
  }
  const AvStrs answers = answer(engine);
  const char *query = text(av_get(input, "query"));
  if (answers.len == 0) {
    av_notef(t, "%s holds for nothing", query);
  } else if (answers.items[0][0] == '\0') {
    av_notef(t, "%s holds", query);
  } else {
    const char *names = "";
    for (int k = 0; k < answers.len; k++) {
      names = av_format("%s%s%s", names, names[0] == '\0' ? "" : ", ", answers.items[k]);
    }
    av_notef(t, "%s holds for %s", query, names);
  }
  if (nmethods == 2) {
    av_notef(t, "Both methods derive the same facts in the same rounds: %s fired rules %d times, %s %d times",
             av_at_str(method_list, 0), totals[0], av_at_str(method_list, 1), totals[1]);
  }
}

ALGOVIZ_TOPIC("developer-tools/datalog-evaluation", run);
