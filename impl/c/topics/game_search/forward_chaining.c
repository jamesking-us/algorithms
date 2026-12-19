// Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.
#include "algoviz/topic.h"

// Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
// Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
// rule, and every rule an arrow to its conclusion.
typedef struct {
  AvStrs names;
  AvInts *premises;
  int *conclusion;
  int rule_count;
  AvInts facts;
  bool *is_fact;
  int goal;
} Rules;

static int symbol_index(const Rules *rules, const char *name) {
  for (int i = 0; i < rules->names.len; i++) {
    if (strcmp(rules->names.items[i], name) == 0) {
      return i;
    }
  }
  return -1;
}

static Rules new_rules(const AvJson *input) {
  Rules rules = {0};
  const AvJson *symbols = av_get(input, "symbols");
  for (int i = 0; i < av_len(symbols); i++) {
    av_push(&rules.names, av_get_str(av_at(symbols, i), "label"));
  }
  const AvJson *given = av_get(input, "rules");
  rules.rule_count = av_len(given);
  rules.premises = AV_NEW(AvInts, rules.rule_count);
  rules.conclusion = AV_NEW(int, rules.rule_count);
  for (int r = 0; r < rules.rule_count; r++) {
    const AvJson *premise = av_get(av_at(given, r), "if");
    for (int i = 0; i < av_len(premise); i++) {
      av_push(&rules.premises[r], symbol_index(&rules, av_at_str(premise, i)));
    }
    rules.conclusion[r] = symbol_index(&rules, av_get_str(av_at(given, r), "then"));
  }
  rules.is_fact = AV_NEW(bool, rules.names.len);
  const AvJson *facts = av_get(input, "facts");
  for (int i = 0; i < av_len(facts); i++) {
    av_push(&rules.facts, symbol_index(&rules, av_at_str(facts, i)));
    rules.is_fact[av_last(&rules.facts)] = true;
  }
  rules.goal = symbol_index(&rules, av_get_str(input, "goal"));
  return rules;
}

static int symbol_count(const Rules *rules) { return rules->names.len; }

static const char *name_of(const Rules *rules, int symbol) { return rules->names.items[symbol]; }

// The graph node of a rule.
static int node_of(const Rules *rules, int rule) { return symbol_count(rules) + rule; }

static AvJson *point(const char *label, double x, double y) {
  AvJson *node = av_json_object();
  av_json_put(node, "label", av_str(label));
  av_json_put(node, "x", av_real(x));
  av_json_put(node, "y", av_real(y));
  return node;
}

static AvJson *drawing(const Rules *rules, const AvJson *input) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  const AvJson *symbols = av_get(input, "symbols");
  for (int i = 0; i < av_len(symbols); i++) {
    const AvJson *s = av_at(symbols, i);
    av_json_push(nodes, av_json(point(av_get_str(s, "label"), av_get_real(s, "x"), av_get_real(s, "y"))));
  }
  const AvJson *given = av_get(input, "rules");
  for (int r = 0; r < av_len(given); r++) {
    const AvJson *rule = av_at(given, r);
    av_json_push(nodes, av_json(point(av_format("r%d", r + 1), av_get_real(rule, "x"), av_get_real(rule, "y"))));
    for (int k = 0; k < rules->premises[r].len; k++) {
      av_json_push(edges, av_int_list(((int[]){rules->premises[r].items[k], node_of(rules, r)}), 2));
    }
    av_json_push(edges, av_int_list(((int[]){node_of(rules, r), rules->conclusion[r]}), 2));
  }
  return spec;
}

// Mark the rules that derived a symbol, all the way down to the facts.
static void show_proof(const Rules *rules, AvGraph *graph, int symbol, const int *used) {
  av_graph_mark_node(graph, symbol, "path");
  const int r = used[symbol];
  if (r == -1) {
    return;  // a fact
  }
  av_graph_mark_edge(graph, node_of(rules, r), symbol, "path");
  av_graph_mark_node(graph, node_of(rules, r), "path");
  for (int k = 0; k < rules->premises[r].len; k++) {
    const int p = rules->premises[r].items[k];
    av_graph_mark_edge(graph, p, node_of(rules, r), "path");
    show_proof(rules, graph, p, used);
  }
}

// Fire every rule whose premises are all known, until the goal is derived or nothing new follows.
// Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
// true but not yet used.
static bool forward_chaining(const Rules *rules, AvGraph *graph, AvTracer *t) {
  int *count = AV_NEW(int, rules->rule_count);
  for (int r = 0; r < rules->rule_count; r++) {
    count[r] = rules->premises[r].len;
  }
  for (int r = 0; r < rules->rule_count; r++) {
    av_graph_set_value(graph, node_of(rules, r), count[r]);
  }
  bool *known = AV_NEW(bool, symbol_count(rules));
  int *used = AV_NEW(int, symbol_count(rules));  // the rule that first derived each symbol
  for (int s = 0; s < symbol_count(rules); s++) used[s] = -1;
  AvQueue *agenda = av_queue(t, "agenda", "rules");
  for (int k = 0; k < rules->facts.len; k++) {
    const int fact = rules->facts.items[k];
    av_queue_push(agenda, fact);
    av_graph_mark_node(graph, fact, "frontier");
  }
  while (!av_queue_empty(agenda)) {
    const int p = av_queue_pop(agenda);
    if (p == rules->goal) {
      known[p] = true;
      av_notef(t, "%s is on the agenda: the goal follows from the facts", name_of(rules, p));
      show_proof(rules, graph, p, used);
      return true;
    }
    if (known[p]) {
      continue;
    }
    known[p] = true;
    av_graph_mark_node(graph, p, "done");
    for (int k = 0; k < av_graph_degree(graph, p); k++) {
      const int rule_node = av_graph_neighbor(graph, p, k);
      const int r = rule_node - symbol_count(rules);
      count[r]--;
      av_graph_set_value(graph, rule_node, count[r]);
      if (count[r] == 0) {
        // Every premise is known: the rule fires and its conclusion joins the agenda.
        const int q = rules->conclusion[r];
        av_graph_mark_node(graph, rule_node, "done");
        av_graph_mark_edge(graph, rule_node, q, "done");
        if (used[q] == -1 && !rules->is_fact[q]) {
          used[q] = r;
        }
        av_queue_push(agenda, q);
        av_graph_mark_node(graph, q, "frontier");
      }
    }
  }
  av_notef(t, "The agenda is empty and %s was never derived: it does not follow", name_of(rules, rules->goal));
  return false;
}

// Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
// every premise of that rule holds. A symbol already being proved further up is not tried again.
typedef struct {
  const Rules *rules;
  AvGraph *graph;
  AvTracer *t;
  bool *known;
  bool *open;  // symbols on the stack of goals
  AvStack *goals;
  int *used;  // the rule that proved each symbol
} BackwardChaining;

static BackwardChaining new_backward(const Rules *rules, AvGraph *graph, AvTracer *t) {
  const int n = symbol_count(rules);
  BackwardChaining b = {rules, graph, t, AV_NEW(bool, n), AV_NEW(bool, n), NULL, AV_NEW(int, n)};
  b.goals = av_stack(t, "goals", "rules");
  for (int s = 0; s < n; s++) b.used[s] = -1;
  for (int k = 0; k < rules->facts.len; k++) {
    const int fact = rules->facts.items[k];
    b.known[fact] = true;
    av_graph_mark_node(graph, fact, "done");
  }
  return b;
}

static bool prove(BackwardChaining *b, int q) {
  const Rules *rules = b->rules;
  if (b->known[q]) {
    return true;
  }
  if (b->open[q]) {
    av_notef(b->t, "%s is already being proved further up: going round a loop proves nothing", name_of(rules, q));
    return false;
  }
  av_enter_with(b->t, "prove", {"goal", av_str(name_of(rules, q))});
  b->open[q] = true;
  av_stack_push(b->goals, q);
  av_graph_mark_node(b->graph, q, "active");
  for (int r = 0; r < rules->rule_count; r++) {
    if (rules->conclusion[r] != q) {
      continue;
    }
    av_graph_inspect(b->graph, node_of(rules, r), q);
    av_graph_mark_node(b->graph, node_of(rules, r), "frontier");
    bool holds = true;
    for (int k = 0; k < rules->premises[r].len; k++) {
      if (!prove(b, rules->premises[r].items[k])) {
        holds = false;
        break;
      }
    }
    if (holds) {
      b->known[q] = true;
      b->used[q] = r;
      av_graph_mark_node(b->graph, node_of(rules, r), "done");
      av_graph_mark_edge(b->graph, node_of(rules, r), q, "done");
      av_graph_mark_node(b->graph, q, "done");
      break;
    }
    av_graph_mark_node(b->graph, node_of(rules, r), "rejected");
  }
  if (!b->known[q]) {
    av_graph_mark_node(b->graph, q, "rejected");
  }
  av_stack_pop(b->goals);
  b->open[q] = false;
  av_exit(b->t);
  return b->known[q];
}

// Whether the goal follows from the facts and rules, by the method the input names.
static bool solve(const AvJson *input, AvTracer *t) {
  const Rules rules = new_rules(input);
  AvGraph *graph = av_graph(t, "rules", drawing(&rules, input), NULL);
  av_graph_mark_node(graph, rules.goal, "target");
  if (strcmp(av_get_str(input, "method"), "forward") == 0) {
    return forward_chaining(&rules, graph, t);
  }
  BackwardChaining backward = new_backward(&rules, graph, t);
  if (prove(&backward, rules.goal)) {
    av_notef(t, "%s is proved: the goal follows from the facts", name_of(&rules, rules.goal));
    show_proof(&rules, graph, rules.goal, backward.used);
    return true;
  }
  av_notef(t, "Every rule for %s failed: it does not follow", name_of(&rules, rules.goal));
  return false;
}

static void run(const AvJson *input, AvTracer *t) { solve(input, t); }

ALGOVIZ_TOPIC("game-search/forward-chaining", run);
