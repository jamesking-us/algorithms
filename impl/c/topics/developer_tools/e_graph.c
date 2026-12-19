// E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
// in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.
#include "algoviz/topic.h"

enum { kUnknown = 1000000 };  // the cost of a class no term has been found for yet

// An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts with
// `?` is a pattern variable, which matches anything. Terms are never changed once made.
typedef struct Term Term;
typedef AV_VEC(Term) Terms;
struct Term {
  const char *op;
  Terms kids;
};

// The term that starts at token `at`, which is left at the token after it.
static Term read_term(const AvStrs *tokens, int *at) {
  if (*at >= tokens->len || strcmp(tokens->items[*at], ")") == 0) {
    av_fail("a term is missing");
  }
  if (strcmp(tokens->items[*at], "(") != 0) {
    return (Term){tokens->items[(*at)++], {0}};
  }
  if (*at + 1 >= tokens->len || strcmp(tokens->items[*at + 1], "(") == 0 ||
      strcmp(tokens->items[*at + 1], ")") == 0) {
    av_fail("an operator is missing");
  }
  Term term = {tokens->items[*at + 1], {0}};
  *at += 2;
  while (*at < tokens->len && strcmp(tokens->items[*at], ")") != 0) {
    const Term kid = read_term(tokens, at);
    av_push(&term.kids, kid);
  }
  if (*at == tokens->len) {
    av_fail("a closing bracket is missing");
  }
  (*at)++;
  return term;
}

// `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf.
static Term parse(const char *source) {
  AvStrs tokens = {0};
  const char *text = av_format("%s ", source);
  int start = -1;  // where the current word starts, or -1
  for (int i = 0; text[i] != '\0'; i++) {
    const char c = text[i];
    if (c == ' ' || c == '(' || c == ')') {
      if (start >= 0) {
        av_push(&tokens, av_format("%.*s", i - start, text + start));
        start = -1;
      }
      if (c != ' ') {
        av_push(&tokens, av_format("%c", c));
      }
    } else if (start < 0) {
      start = i;
    }
  }
  int at = 0;
  const Term term = read_term(&tokens, &at);
  if (at != tokens.len) {
    av_fail("there is text after the end of the term");
  }
  return term;
}

static const char *show(const Term *term) {
  if (term->kids.len == 0) {
    return term->op;
  }
  const char *text = "";
  for (int k = 0; k < term->kids.len; k++) {
    const Term *kid = &term->kids.items[k];
    if (k > 0) {
      text = av_format("%s %s ", text, term->op);
    }
    text = kid->kids.len == 0 ? av_format("%s%s", text, show(kid)) : av_format("%s(%s)", text, show(kid));
  }
  return text;
}

static const char *without_spaces(const char *text) {
  char *out = av_strdup(text);
  int n = 0;
  for (int i = 0; text[i] != '\0'; i++) {
    if (text[i] != ' ') {
      out[n++] = text[i];
    }
  }
  out[n] = '\0';
  return out;
}

static bool same(const Term *a, const Term *b) {
  if (strcmp(a->op, b->op) != 0 || a->kids.len != b->kids.len) {
    return false;
  }
  for (int k = 0; k < a->kids.len; k++) {
    if (!same(&a->kids.items[k], &b->kids.items[k])) {
      return false;
    }
  }
  return true;
}

static bool is_variable(const Term *pattern) { return pattern->op[0] == '?'; }

typedef struct {
  const char *name;
  Term lhs;
  Term rhs;
} Rule;

// What one operator costs; anything the table does not list, such as a leaf, costs 1.
static int cost_of(const char *op, const AvJson *costs) { return av_has(costs, op) ? (int)av_get_int(costs, op) : 1; }

static int term_cost(const Term *term, const AvJson *costs) {
  int cost = cost_of(term->op, costs);
  for (int k = 0; k < term->kids.len; k++) {
    cost += term_cost(&term->kids.items[k], costs);
  }
  return cost;
}

// The number of operators and leaves in a term.
static int term_size(const Term *term) {
  int size = 1;
  for (int k = 0; k < term->kids.len; k++) {
    size += term_size(&term->kids.items[k]);
  }
  return size;
}

// -- rewriting one term at a time ------------------------------------------------------

// The terms that the variables of a pattern stand for.
typedef struct {
  AvStrs names;
  Terms terms;
} TermBindings;

// Whether the pattern fits the term, binding the pattern's variables in `bound`.
static bool match_term(const Term *pattern, const Term *term, TermBindings *bound) {
  if (is_variable(pattern)) {
    const int known = av_strs_index(&bound->names, pattern->op);
    if (known >= 0) {
      return same(&bound->terms.items[known], term);
    }
    av_push(&bound->names, pattern->op);
    av_push(&bound->terms, *term);
    return true;
  }
  if (strcmp(pattern->op, term->op) != 0 || pattern->kids.len != term->kids.len) {
    return false;
  }
  for (int k = 0; k < pattern->kids.len; k++) {
    if (!match_term(&pattern->kids.items[k], &term->kids.items[k], bound)) {
      return false;
    }
  }
  return true;
}

static Term substitute(const Term *pattern, const TermBindings *bound) {
  if (is_variable(pattern)) {
    const int known = av_strs_index(&bound->names, pattern->op);
    if (known < 0) {
      av_fail("%s is not bound", pattern->op);
    }
    return bound->terms.items[known];
  }
  Term term = {pattern->op, {0}};
  for (int k = 0; k < pattern->kids.len; k++) {
    const Term kid = substitute(&pattern->kids.items[k], bound);
    av_push(&term.kids, kid);
  }
  return term;
}

// Apply the rule at the first place it fits, looking at a term before its arguments. Returns false if
// it fits nowhere.
static bool rewrite_first(const Term *term, const Rule *rule, Term *out) {
  TermBindings bound = {{0}, {0}};
  if (match_term(&rule->lhs, term, &bound)) {
    *out = substitute(&rule->rhs, &bound);
    return true;
  }
  for (int k = 0; k < term->kids.len; k++) {
    Term changed;
    if (rewrite_first(&term->kids.items[k], rule, &changed)) {
      Term copy = {term->op, {0}};
      for (int j = 0; j < term->kids.len; j++) {
        av_push(&copy.kids, j == k ? changed : term->kids.items[j]);
      }
      *out = copy;
      return true;
    }
  }
  return false;
}

// Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and forget
// the term it replaced. Stops when no rule fits or after `max_steps` steps.
static Term greedy(Term term, const Rule *rules, int nrules, int max_steps, AvTracer *t) {
  AvText *strip = av_text(t, "rewriting", without_spaces(show(&term)));
  for (int step = 1; step <= max_steps; step++) {
    Term changed;
    bool found = false;
    for (int r = 0; r < nrules; r++) {
      found = rewrite_first(&term, &rules[r], &changed);
      if (found) {
        av_set(t, "greedy step", av_str(av_format("%d: %s", step, rules[r].name)));
        break;
      }
    }
    if (!found) {
      av_notef(t, "No rule fits %s: rewriting one step at a time ends here", show(&term));
      return term;
    }
    av_text_splice(strip, 0, av_text_size(strip), without_spaces(show(&changed)));
    term = changed;
  }
  av_notef(t, "Stopped after %d steps with a rule still fitting", max_steps);
  return term;
}

// -- the e-graph -----------------------------------------------------------------------

// The classes that the variables of a pattern stand for.
typedef struct {
  AvStrs names;
  AvInts classes;
} Bindings;
typedef AV_VEC(Bindings) BindingsList;

static Bindings extend_bindings(const Bindings *bound, const char *name, int cls) {
  Bindings out = {{0}, {0}};
  for (int k = 0; k < bound->names.len; k++) {
    av_push(&out.names, bound->names.items[k]);
    av_push(&out.classes, bound->classes.items[k]);
  }
  av_push(&out.names, name);
  av_push(&out.classes, cls);
  return out;
}

static int binding_of(const Bindings *bound, const char *name) {
  const int known = av_strs_index(&bound->names, name);
  if (known < 0) {
    av_fail("%s is not bound", name);
  }
  return bound->classes.items[known];
}

typedef AV_VEC(AvInts) IntsList;

// E-nodes grouped into e-classes of equal terms.
//
// E-node i has an operator and argument classes. `parent` is a union-find forest over the node
// numbers: a class is named by the smallest node in it, and find(i) gives the class of node i.
// `memo` maps an operator with its argument classes to the node that already stands for it, so the
// same term is never stored twice (hash-consing).
typedef struct {
  AvTracer *t;
  const AvJson *costs;
  int max_nodes;
  AvStrs op;
  IntsList args;
  AvInts parent;
  AV_VEC(bool) alive;  // false for a node that has become a copy of an earlier one
  AvInts shown;        // the class each row of the table shows
  AvStrs memo_keys;
  AvInts memo_nodes;
  bool full;
  AvGrid *table;
} EGraph;

static int graph_size(const EGraph *g) { return g->op.len; }

static int find(EGraph *g, int a) {
  while (g->parent.items[a] != a) {
    g->parent.items[a] = g->parent.items[g->parent.items[a]];
    a = g->parent.items[a];
  }
  return a;
}

static const char *key_of(EGraph *g, const char *op, const AvInts *args) {
  const char *key = av_format("%s(", op);
  for (int k = 0; k < args->len; k++) {
    key = av_format("%s%s%d", key, k == 0 ? "" : ",", find(g, args->items[k]));
  }
  return av_format("%s)", key);
}

// The class of the term `op(args)`, adding a node for it unless one exists. Returns -1 when the
// graph is full.
static int add(EGraph *g, const char *op, const AvInts *args) {
  const char *key = key_of(g, op, args);
  const int known = av_strs_index(&g->memo_keys, key);
  if (known >= 0) {
    return find(g, g->memo_nodes.items[known]);
  }
  if (graph_size(g) == g->max_nodes) {
    g->full = true;
    return -1;
  }
  const int node = graph_size(g);
  AvInts classes = {0};
  const char *label = op;
  for (int k = 0; k < args->len; k++) {
    av_push(&classes, find(g, args->items[k]));
    label = av_format("%se%d", classes.len == 1 ? "" : av_format("%s %s ", label, op), av_last(&classes));
  }
  av_push(&g->op, op);
  av_push(&g->args, classes);
  av_push(&g->parent, node);
  av_push(&g->alive, true);
  av_push(&g->shown, node);
  av_push(&g->memo_keys, key);
  av_push(&g->memo_nodes, node);
  av_grid_add_row(g->table, av_format("e%d: %s", node, label));
  av_grid_set(g->table, node, 0, node);
  return node;
}

static int add_term(EGraph *g, const Term *term) {
  AvInts args = {0};
  for (int k = 0; k < term->kids.len; k++) {
    const int arg = add_term(g, &term->kids.items[k]);
    av_push(&args, arg);
  }
  return add(g, term->op, &args);
}

// Declare two classes equal. Returns false if they already were.
static bool unite(EGraph *g, int a, int b) {
  a = find(g, a);
  b = find(g, b);
  if (a == b) {
    return false;
  }
  g->parent.items[a < b ? b : a] = a < b ? a : b;
  for (int node = 0; node < graph_size(g); node++) {
    const int cls = find(g, node);
    if (g->shown.items[node] != cls) {
      g->shown.items[node] = cls;
      av_grid_set(g->table, node, 0, cls);
    }
  }
  return true;
}

// Restore the invariant after unions: two nodes with the same operator and equal argument classes
// are the same term, so their classes are merged and the later node is retired.
static void rebuild(EGraph *g) {
  bool changed = true;
  while (changed) {
    changed = false;
    AvStrs keys = {0};
    AvInts nodes = {0};
    for (int node = 0; node < graph_size(g); node++) {
      if (!g->alive.items[node]) {
        continue;
      }
      const char *key = key_of(g, g->op.items[node], &g->args.items[node]);
      const int known = av_strs_index(&keys, key);
      if (known < 0) {
        av_push(&keys, key);
        av_push(&nodes, node);
        continue;
      }
      g->alive.items[node] = false;
      av_grid_mark(g->table, node, 0, "rejected");
      if (unite(g, nodes.items[known], node)) {
        changed = true;
      }
    }
    g->memo_keys = keys;
    g->memo_nodes = nodes;
  }
}

// Every way the pattern fits some term of the class, as bindings of its variables to classes.
static BindingsList match(EGraph *g, const Term *pattern, int cls, const Bindings *bound) {
  cls = find(g, cls);
  BindingsList found = {0};
  if (is_variable(pattern)) {
    const int known = av_strs_index(&bound->names, pattern->op);
    if (known >= 0) {
      if (find(g, bound->classes.items[known]) == cls) {
        av_push(&found, *bound);
      }
      return found;
    }
    av_push(&found, extend_bindings(bound, pattern->op, cls));
    return found;
  }
  for (int node = 0; node < graph_size(g); node++) {
    if (!g->alive.items[node] || find(g, node) != cls) {
      continue;
    }
    if (strcmp(g->op.items[node], pattern->op) != 0 || g->args.items[node].len != pattern->kids.len) {
      continue;
    }
    BindingsList partial = {0};
    av_push(&partial, *bound);
    for (int k = 0; k < pattern->kids.len; k++) {
      BindingsList extended = {0};
      for (int b = 0; b < partial.len; b++) {
        const Bindings bindings = partial.items[b];
        const BindingsList more = match(g, &pattern->kids.items[k], g->args.items[node].items[k], &bindings);
        for (int m = 0; m < more.len; m++) {
          av_push(&extended, more.items[m]);
        }
      }
      partial = extended;
    }
    for (int b = 0; b < partial.len; b++) {
      av_push(&found, partial.items[b]);
    }
  }
  return found;
}

// Add the pattern with its variables filled in. Returns its class, or -1 if the graph is full.
static int instantiate(EGraph *g, const Term *pattern, const Bindings *bound) {
  if (is_variable(pattern)) {
    return binding_of(bound, pattern->op);
  }
  AvInts args = {0};
  for (int k = 0; k < pattern->kids.len; k++) {
    const int arg = instantiate(g, &pattern->kids.items[k], bound);
    if (arg == -1) {
      return -1;
    }
    av_push(&args, arg);
  }
  return add(g, pattern->op, &args);
}

typedef struct {
  int rule;
  int cls;
  Bindings bindings;
} Match;
typedef AV_VEC(Match) Matches;

// Apply every rule everywhere it fits, adding the result beside what it matched instead of in its
// place, until a round adds nothing. Returns false if a limit stopped it first.
static bool saturate(EGraph *g, const Rule *rules, int nrules, AvGrid *rule_table, int max_iterations) {
  int *merges = AV_NEW(int, nrules + 1);
  int *shown = AV_NEW(int, nrules + 1);
  for (int r = 0; r < nrules; r++) {
    shown[r] = -1;
  }
  const Bindings none = {{0}, {0}};
  for (int iteration = 1; iteration <= max_iterations; iteration++) {
    av_set(g->t, "iteration", av_int(iteration));
    Matches matches = {0};
    for (int r = 0; r < nrules; r++) {
      int count = 0;
      for (int cls = 0; cls < graph_size(g); cls++) {
        if (find(g, cls) == cls) {
          const BindingsList found = match(g, &rules[r].lhs, cls, &none);
          for (int b = 0; b < found.len; b++) {
            av_push(&matches, (Match){r, cls, found.items[b]});
            count++;
          }
        }
      }
      if (count != shown[r]) {
        shown[r] = count;
        av_grid_set(rule_table, r, 0, count);
      }
    }
    const int before = graph_size(g);
    bool merged = false;
    for (int m = 0; m < matches.len; m++) {  // all matches were found before anything is changed
      const Match *found = &matches.items[m];
      const int result = instantiate(g, &rules[found->rule].rhs, &found->bindings);
      if (result == -1) {
        break;
      }
      if (unite(g, found->cls, result)) {
        merged = true;
        merges[found->rule]++;
        av_grid_set(rule_table, found->rule, 1, merges[found->rule]);
      }
    }
    rebuild(g);
    av_set(g->t, "e-nodes", av_int(graph_size(g)));
    if (g->full) {
      return false;
    }
    if (graph_size(g) == before && !merged) {
      return true;
    }
  }
  return false;
}

static Term build(EGraph *g, int cls, const int *choice) {
  const int node = choice[cls];
  av_grid_mark(g->table, node, 1, "path");
  Term term = {g->op.items[node], {0}};
  for (int k = 0; k < g->args.items[node].len; k++) {
    const Term kid = build(g, find(g, g->args.items[node].items[k]), choice);
    av_push(&term.kids, kid);
  }
  return term;
}

// The cheapest term of a class. The cost of a node is its operator's cost plus the cost of the
// cheapest term of each argument class; repeat until no class gets cheaper.
static Term extract(EGraph *g, int root) {
  const int n = graph_size(g);
  int *best = AV_NEW(int, n);  // by class: the cost of its cheapest term, and the node at its top
  int *choice = AV_NEW(int, n);
  int *node_cost = AV_NEW(int, n);
  for (int k = 0; k < n; k++) {
    best[k] = kUnknown;
    choice[k] = -1;
    node_cost[k] = kUnknown;
  }
  bool changed = true;
  while (changed) {
    changed = false;
    for (int node = 0; node < n; node++) {
      if (!g->alive.items[node]) {
        continue;
      }
      int cost = cost_of(g->op.items[node], g->costs);
      for (int k = 0; k < g->args.items[node].len; k++) {
        const int sum = cost + best[find(g, g->args.items[node].items[k])];
        cost = sum < kUnknown ? sum : kUnknown;
      }
      node_cost[node] = cost;
      const int cls = find(g, node);
      if (cost < best[cls]) {
        best[cls] = cost;
        choice[cls] = node;
        changed = true;
      }
    }
  }
  for (int node = 0; node < n; node++) {
    if (g->alive.items[node] && node_cost[node] < kUnknown) {
      av_grid_set(g->table, node, 1, node_cost[node]);
    }
  }
  return build(g, find(g, root), choice);
}

static void new_egraph(EGraph *g, const AvJson *costs, int max_nodes, AvTracer *t) {
  *g = (EGraph){0};
  g->t = t;
  g->costs = costs;
  g->max_nodes = max_nodes;
  static const char *const no_rows[] = {""};
  const char *columns[] = {"class", "cost"};
  g->table = av_table(t, "e-nodes", no_rows, 0, columns, 2);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Copy of an earlier node");
  av_legend(t, "path", "In the cheapest term");
  const Term expression = parse(av_get_str(input, "expression"));
  const AvJson *rule_specs = av_get(input, "rules");
  const int nrules = av_len(rule_specs);
  Rule *rules = AV_NEW(Rule, nrules + 1);
  const char **rule_labels = AV_NEW(const char *, nrules + 1);
  for (int r = 0; r < nrules; r++) {
    const AvJson *rule = av_at(rule_specs, r);
    rules[r].name = av_get_str(rule, "name");
    rules[r].lhs = parse(av_get_str(rule, "lhs"));
    rules[r].rhs = parse(av_get_str(rule, "rhs"));
    rule_labels[r] = av_format("%s: %s => %s", rules[r].name, show(&rules[r].lhs), show(&rules[r].rhs));
  }
  const AvJson *costs = av_get(input, "costs");
  const int max_nodes = (int)av_get_int(input, "max_nodes");
  if (term_size(&expression) > max_nodes) {
    av_fail("max_nodes is too small to hold the expression");
  }
  const char *rule_columns[] = {"matches", "merges"};
  AvGrid *rule_table = av_table(t, "rules", rule_labels, nrules, rule_columns, 2);
  av_set(t, "start cost", av_int(term_cost(&expression, costs)));
  const Term stuck = greedy(expression, rules, nrules, (int)av_get_int(input, "max_greedy_steps"), t);
  av_set(t, "greedy cost", av_int(term_cost(&stuck, costs)));

  EGraph *graph = AV_NEW(EGraph, 1);
  new_egraph(graph, costs, max_nodes, t);
  const int root = add_term(graph, &expression);
  const bool saturated = saturate(graph, rules, nrules, rule_table, (int)av_get_int(input, "max_iterations"));
  if (saturated) {
    av_notef(t,
             "A whole round added nothing: the e-graph is saturated with %d e-nodes, and holds every form the rules "
             "can reach",
             graph_size(graph));
  } else {
    av_notef(t,
             "Stopped at the limit with %d e-nodes and rules still adding more: the answer is the best form found so "
             "far, not the best there is",
             graph_size(graph));
  }
  const Term best = extract(graph, root);
  av_set(t, "best", av_str(show(&best)));
  av_set(t, "best cost", av_int(term_cost(&best, costs)));
}

ALGOVIZ_TOPIC("developer-tools/e-graph", run);
