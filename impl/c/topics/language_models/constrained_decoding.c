// Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses.
#include "algoviz/topic.h"

static const char *const END = "<end>";  // the token that stops decoding

typedef AvStrs Tokens;

// Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token.
static bool fits(const char *kind, const char *token) {
  if (strcmp(kind, "string") == 0) return token[0] == '"';
  if (strcmp(kind, "number") == 0) return token[0] == '-' || ('0' <= token[0] && token[0] <= '9');
  return strcmp(token, kind) == 0;
}

typedef struct {
  int target;
  const char *kind;
} Arrow;
typedef AV_VEC(Arrow) Arrows;

// A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start.
typedef struct {
  AvGraph *graph;
  int accept;
  Arrows *arrows;  // (target, kind) by state
} Machine;

static Machine machine_new(AvGraph *graph, const char *const *kinds, int accept) {
  Machine m = {graph, accept, AV_NEW(Arrows, av_graph_size(graph))};
  for (int e = 0; e < av_graph_edge_count(graph); e++) {
    const AvEdge edge = av_graph_edge(graph, e);
    av_push(&m.arrows[edge.u], (Arrow){edge.v, kinds[e]});
    av_graph_label_edge(graph, edge.u, edge.v, kinds[e]);
  }
  return m;
}

// The state reached by reading `token` in `state`, or -1 if no arrow accepts it.
static int machine_step(const Machine *m, int state, const char *token) {
  for (int k = 0; k < m->arrows[state].len; k++) {
    if (fits(m->arrows[state].items[k].kind, token)) return m->arrows[state].items[k].target;
  }
  return -1;
}

// The allowed token with the highest score in this step's row; the earliest of several equal. -1 if none.
static int highest(const AvGrid *scores, int step, const bool *allowed) {
  int best = -1;
  for (int c = 0; c < av_grid_cols(scores); c++) {
    if (allowed[c] && (best < 0 || av_grid_real_value(scores, step, c) > av_grid_real_value(scores, step, best))) {
      best = c;
    }
  }
  return best;
}

// Take the top-scoring token at every step, whatever it is, until END or the last step.
static Tokens decode_freely(AvGrid *scores, const Tokens *tokens, AvSymbolStack *output) {
  Tokens chosen = {0};
  bool *everything = AV_NEW(bool, tokens->len);
  for (int k = 0; k < tokens->len; k++) everything[k] = true;
  for (int step = 0; step < av_grid_rows(scores); step++) {
    const int best = highest(scores, step, everything);
    av_grid_mark(scores, step, best, "pivot");
    av_symbol_stack_push(output, tokens->items[best]);
    if (strcmp(tokens->items[best], END) == 0) break;
    av_push(&chosen, tokens->items[best]);
  }
  return chosen;
}

// Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state.
static bool parses(Machine *machine, const Tokens *text, AvTracer *t) {
  AvGraph *graph = machine->graph;
  const int length = text->len;
  int state = 0;
  for (int i = 0; i <= length; i++) {
    const char *token = i < length ? text->items[i] : END;
    const int target = machine_step(machine, state, token);
    if (target < 0) {
      av_graph_mark_node(graph, state, "rejected");
      if (i < length) {
        av_notef(t, "Token %d is %s, which no arrow out of state %s accepts: the text does not parse", i + 1, token,
                 av_graph_label(graph, state));
      } else {
        av_notef(t, "The text stops in state %s, before the format is complete: it does not parse",
                 av_graph_label(graph, state));
      }
      return false;
    }
    av_graph_mark_node(graph, state, "visited");
    state = target;
  }
  if (state != machine->accept) {
    av_graph_mark_node(graph, state, "rejected");
    av_notef(t, "The text stops in state %s, before the format is complete: it does not parse",
             av_graph_label(graph, state));
    return false;
  }
  av_graph_mark_node(graph, state, "done");
  return true;
}

// At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.
//
// Returns whether the accepting state was reached, with the text in *out; false if the steps ran out first.
static bool decode_constrained(AvGrid *scores, const Tokens *tokens, Machine *machine, AvSymbolStack *output,
                               AvTracer *t, Tokens *out) {
  AvGraph *graph = machine->graph;
  const int count = tokens->len;
  Tokens chosen = {0};
  int state = 0;
  av_graph_mark_node(graph, state, "active");
  bool *allowed = AV_NEW(bool, count);
  for (int step = 0; step < av_grid_rows(scores); step++) {
    for (int c = 0; c < count; c++) allowed[c] = machine_step(machine, state, tokens->items[c]) >= 0;
    for (int c = 0; c < count; c++) {
      if (!allowed[c]) av_grid_mark(scores, step, c, "rejected");
    }
    const int best = highest(scores, step, allowed);
    if (best < 0) {
      av_notef(t, "No token in the vocabulary fits state %s: decoding is stuck", av_graph_label(graph, state));
      return false;
    }
    av_grid_mark(scores, step, best, "path");
    av_symbol_stack_push(output, tokens->items[best]);
    const int target = machine_step(machine, state, tokens->items[best]);
    av_graph_mark_edge(graph, state, target, "path");
    if (target != state) av_graph_mark_node(graph, state, "visited");
    if (strcmp(tokens->items[best], END) != 0) av_push(&chosen, tokens->items[best]);
    state = target;
    if (state == machine->accept) {
      av_graph_mark_node(graph, state, "done");
      *out = chosen;
      return true;
    }
    av_graph_mark_node(graph, state, "active");
  }
  av_notef(t, "The steps ran out in state %s: a mask cannot finish a text that is cut short",
           av_graph_label(graph, state));
  return false;
}

// The tokens written one after another, as the text they make.
static const char *joined(const Tokens *tokens) {
  const char *text = "";
  for (int k = 0; k < tokens->len; k++) text = av_format("%s%s", text, tokens->items[k]);
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Unconstrained choice");
  av_legend(t, "rejected", "Not allowed here");
  av_legend(t, "path", "Constrained choice");
  av_legend(t, "active", "Current state");
  av_legend(t, "visited", "State passed");
  av_legend(t, "done", "Accepted");
  AvGrid *scores = av_grid(t, "scores", av_get(input, "scores"));
  const AvJson *labels = av_get(av_get(input, "scores"), "col_labels");
  const Tokens tokens = {av_as_strs(labels), av_len(labels), av_len(labels)};
  const char **kinds = av_as_strs(av_get(input, "kinds"));
  Machine machine = machine_new(av_graph(t, "machine", av_get(input, "machine"), NULL), kinds,
                                (int)av_get_int(input, "accept"));

  AvSymbolStack *free_output = av_symbol_stack(t, "unconstrained output");
  const Tokens text = decode_freely(scores, &tokens, free_output);
  if (parses(&machine, &text, t)) {
    av_notef(t, "The unconstrained text %s happens to parse: nothing guaranteed it", joined(&text));
  }

  AvSymbolStack *masked_output = av_symbol_stack(t, "constrained output");
  Tokens masked = {0};
  if (decode_constrained(scores, &tokens, &machine, masked_output, t, &masked)) {
    av_notef(t, "The constrained text %s parses: every token followed an arrow of the machine", joined(&masked));
  }
}

ALGOVIZ_TOPIC("language-models/constrained-decoding", run);
