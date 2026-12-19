// SSA construction: find which block dominates which, place a phi function wherever two definitions of
// a variable can meet, and rename so that every name is assigned exactly once.
#include "algoviz/topic.h"

// Variables start with a small letter. `if` and `return` are keywords, and a name that ends with a
// bracket, such as `f(`, is a function.
static bool is_variable(const char *token) {
  const size_t n = strlen(token);
  return token[0] >= 'a' && token[0] <= 'z' && token[n - 1] != '(' && strcmp(token, "if") != 0 &&
         strcmp(token, "return") != 0;
}

static char last_char(const char *text) { return text[strlen(text) - 1]; }

// Tokens as source text: spaces between them, except inside the brackets of a call.
static const char *join(const AvStrs *tokens) {
  const char *text = "";
  for (int k = 0; k < tokens->len; k++) {
    if (k > 0 && last_char(tokens->items[k - 1]) != '(' && strcmp(tokens->items[k], ")") != 0 &&
        strcmp(tokens->items[k], ",") != 0) {
      text = av_format("%s ", text);
    }
    text = av_format("%s%s", text, tokens->items[k]);
  }
  return text;
}

// An assignment (target is not empty), a branch or a return.
typedef struct {
  const char *target;
  AvStrs tokens;
} Statement;
typedef AV_VEC(Statement) Statements;

// A phi function at the top of a block: one argument for each predecessor of the block.
typedef struct {
  int variable;
  const char *target;
  const char **arguments;
  int row;  // its row in the table of code
} Phi;
typedef AV_VEC(Phi) Phis;

// A control-flow graph whose block 0 is the entry, and the statements of each block.
//
// A set of blocks is one integer with bit b set when block b is in it.
typedef struct {
  AvGraph *graph;
  AvTracer *t;
  int n;
  AvInts *successors;
  AvInts *predecessors;
  Statements *blocks;
  AvStrs variables;
  AvInts first_row;  // the row of each block's first statement in the table of code
  int *dom;
  int *idom;
  int *frontier;
  Phis *phis;
  int *counter;
  AvInts *stack;
  AvGrid *code;
} SsaBuilder;

static bool has(int set, int b) { return (set >> b & 1) != 0; }

static int count_blocks(int set) {
  int total = 0;
  for (unsigned bits = (unsigned)set; bits != 0; bits >>= 1) {
    total += (int)(bits & 1u);
  }
  return total;
}

// Read the edges and the statements, check the graph, and make the table of code: one row for
// every statement, a column for the name it defines and one for each name it reads.
static AvGrid *make_table(SsaBuilder *s, const AvGraph *graph, const AvJson *blocks, AvTracer *t) {
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    av_push(&s->successors[edge.u], edge.v);
    av_push(&s->predecessors[edge.v], edge.u);
  }
  if (s->predecessors[0].len > 0) {
    av_fail("the entry block must have no predecessor");
  }
  bool *seen = AV_NEW(bool, s->n);
  seen[0] = true;
  AvInts stack = {0};
  av_push(&stack, 0);
  while (stack.len > 0) {
    const int u = av_pop(&stack);
    for (int k = 0; k < s->successors[u].len; k++) {
      const int v = s->successors[u].items[k];
      if (!seen[v]) {
        seen[v] = true;
        av_push(&stack, v);
      }
    }
  }
  for (int b = 0; b < s->n; b++) {
    if (!seen[b]) {
      av_fail("every block must be reachable from the entry");
    }
  }
  AvStrs labels = {0};
  int widest = 1;  // the most names one statement reads, or one phi merges
  for (int b = 0; b < s->n; b++) {
    av_push(&s->first_row, labels.len);
    if (widest < s->predecessors[b].len) {
      widest = s->predecessors[b].len;
    }
    const AvJson *items = av_at(blocks, b);
    for (int i = 0; i < av_len(items); i++) {
      const AvJson *item = av_at(items, i);
      Statement statement = {av_has(item, "def") ? av_get_str(item, "def") : "", {0}};
      AvStrs names = {0};
      av_push(&names, statement.target);
      const AvJson *expr = av_get(item, "expr");
      for (int k = 0; k < av_len(expr); k++) {
        const char *token = av_at_str(expr, k);
        av_push(&statement.tokens, token);
        if (is_variable(token)) {
          av_push(&names, token);
        }
      }
      if (widest < names.len - 1) {
        widest = names.len - 1;
      }
      for (int k = 0; k < names.len; k++) {
        if (names.items[k][0] != '\0' && !av_strs_contains(&s->variables, names.items[k])) {
          av_push(&s->variables, names.items[k]);  // in order of first appearance
        }
      }
      const char *text = statement.target[0] == '\0' ? join(&statement.tokens)
                                                     : av_format("%s = %s", statement.target, join(&statement.tokens));
      av_push(&labels, av_format("%s: %s", av_graph_label(graph, b), text));
      av_push(&s->blocks[b], statement);
    }
  }
  const char **columns = AV_NEW(const char *, widest + 1);
  columns[0] = "defines";
  for (int k = 0; k < widest; k++) {
    columns[k + 1] = av_format("arg %d", k + 1);
  }
  return av_table(t, "code", labels.len > 0 ? labels.items : columns, labels.len, columns, widest + 1);
}

static void new_builder(SsaBuilder *s, AvGraph *graph, const AvJson *blocks, AvTracer *t) {
  const int n = av_graph_size(graph);
  *s = (SsaBuilder){0};
  s->graph = graph;
  s->t = t;
  s->n = n;
  s->successors = AV_NEW(AvInts, n);
  s->predecessors = AV_NEW(AvInts, n);
  s->blocks = AV_NEW(Statements, n);
  s->dom = AV_NEW(int, n);
  s->idom = AV_NEW(int, n);
  for (int b = 0; b < n; b++) {
    s->idom[b] = -1;
  }
  s->frontier = AV_NEW(int, n);
  s->phis = AV_NEW(Phis, n);
  s->code = make_table(s, graph, blocks, t);
  s->counter = AV_NEW(int, s->variables.len + 1);
  s->stack = AV_NEW(AvInts, s->variables.len + 1);
  for (int v = 0; v < s->variables.len; v++) {
    av_push(&s->stack[v], 0);  // version 0 is the value a variable has on entry
  }
}

// The labels of a set of blocks.
static const char *names_of(const SsaBuilder *s, int blocks) {
  const char *text = "";
  for (int b = 0; b < s->n; b++) {
    if (has(blocks, b)) {
      text = av_format("%s%s%s", text, text[0] == '\0' ? "" : " ", av_graph_label(s->graph, b));
    }
  }
  return text;
}

static int index_of(const SsaBuilder *s, const char *name) { return av_strs_index(&s->variables, name); }

// The name that variable v goes by at this point of the walk.
static const char *current(const SsaBuilder *s, int v) {
  return av_format("%s%d", s->variables.items[v], av_last(&s->stack[v]));
}

// A new name for variable v, which is from now on the current one.
static const char *fresh(SsaBuilder *s, int v) {
  s->counter[v]++;
  av_push(&s->stack[v], s->counter[v]);
  return current(s, v);
}

// dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.
//
// The entry is dominated only by itself. Every other block starts with all blocks and is cut down
// to itself plus what all its predecessors agree on, until a whole pass changes nothing.
static int dominators(SsaBuilder *s) {
  const int everything = (1 << s->n) - 1;
  for (int b = 0; b < s->n; b++) {
    s->dom[b] = b == 0 ? 1 : everything;
    av_set(s->t, av_format("dom %s", av_graph_label(s->graph, b)), av_str(names_of(s, s->dom[b])));
  }
  int passes = 0;
  bool changed = true;
  while (changed) {
    changed = false;
    passes++;
    av_set(s->t, "pass", av_int(passes));
    for (int b = 1; b < s->n; b++) {
      av_graph_mark_node(s->graph, b, "active");
      int agreed = everything;
      for (int k = 0; k < s->predecessors[b].len; k++) {
        const int p = s->predecessors[b].items[k];
        av_graph_inspect(s->graph, p, b);
        agreed &= s->dom[p];
      }
      agreed |= 1 << b;
      if (agreed != s->dom[b]) {
        s->dom[b] = agreed;
        av_set(s->t, av_format("dom %s", av_graph_label(s->graph, b)), av_str(names_of(s, agreed)));
        changed = true;
      }
      av_graph_mark_node(s->graph, b, "idle");
    }
  }
  av_set(s->t, "pass", av_null());
  return passes;
}

// idom[b], the closest block that dominates b and is not b. These links form a tree with the entry
// at its root.
//
// The dominators of a block lie on one chain from the entry, so the closest is the one with the
// most dominators of its own.
static void immediate_dominators(SsaBuilder *s) {
  for (int b = 1; b < s->n; b++) {
    int best = -1;
    for (int d = 0; d < s->n; d++) {
      if (d != b && has(s->dom[b], d)) {
        if (best == -1 || count_blocks(s->dom[d]) > count_blocks(s->dom[best])) {
          best = d;
        }
      }
    }
    s->idom[b] = best;
  }
  for (int b = 0; b < s->n; b++) {
    av_set(s->t, av_format("dom %s", av_graph_label(s->graph, b)), av_null());
  }
  for (int b = 1; b < s->n; b++) {
    av_set(s->t, av_format("idom %s", av_graph_label(s->graph, b)), av_str(av_graph_label(s->graph, s->idom[b])));
  }
}

// frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
// dominates, but b does not strictly dominate the block itself.
//
// For each block with several predecessors, climb the idom links from each predecessor and stop
// at the block's own immediate dominator: every block passed has it in its frontier.
static void frontiers(SsaBuilder *s) {
  for (int b = 0; b < s->n; b++) {
    if (s->predecessors[b].len < 2) {
      continue;
    }
    for (int k = 0; k < s->predecessors[b].len; k++) {
      const int p = s->predecessors[b].items[k];
      av_graph_inspect(s->graph, p, b);
      int runner = p;
      while (runner != s->idom[b]) {
        if (!has(s->frontier[runner], b)) {
          s->frontier[runner] |= 1 << b;
          av_set(s->t, av_format("DF %s", av_graph_label(s->graph, runner)), av_str(names_of(s, s->frontier[runner])));
        }
        runner = s->idom[runner];
      }
    }
  }
}

// Give a variable a phi at every block in the dominance frontier of a block that assigns it. The
// phi is itself an assignment, so its block's frontier counts too. Returns the number placed.
static int place_phis(SsaBuilder *s) {
  int placed = 0;
  for (int v = 0; v < s->variables.len; v++) {
    const char *name = s->variables.items[v];
    AvInts work = {0};
    for (int b = 0; b < s->n; b++) {
      bool assigns = false;
      for (int k = 0; k < s->blocks[b].len; k++) {
        assigns = assigns || strcmp(s->blocks[b].items[k].target, name) == 0;
      }
      if (assigns) {
        av_push(&work, b);
      }
    }
    if (work.len == 0) {
      continue;
    }
    av_set(s->t, "variable", av_str(name));
    bool *queued = AV_NEW(bool, s->n);
    for (int k = 0; k < work.len; k++) {
      queued[work.items[k]] = true;
      av_graph_mark_node(s->graph, work.items[k], "done");
    }
    bool *has_phi = AV_NEW(bool, s->n);
    int found = 0;
    for (int next = 0; next < work.len; next++) {
      const int b = work.items[next];
      for (int d = 0; d < s->n; d++) {
        if (has(s->frontier[b], d) && !has_phi[d]) {
          has_phi[d] = true;
          Phi phi = {v, "", AV_NEW(const char *, s->predecessors[d].len + 1), -1};
          found++;
          av_graph_mark_node(s->graph, d, "target");
          phi.row = av_grid_add_row(s->code, av_format("%s: %s = phi", av_graph_label(s->graph, d), name));
          av_grid_mark(s->code, phi.row, 0, "target");
          av_push(&s->phis[d], phi);
          av_notef(s->t, "Phi for %s at %s: it is in the dominance frontier of %s, which assigns %s", name,
                   av_graph_label(s->graph, d), av_graph_label(s->graph, b), name);
          if (!queued[d]) {
            queued[d] = true;
            av_push(&work, d);
          }
        }
      }
    }
    if (found == 0) {
      av_notef(s->t, "No phi for %s: the blocks that assign it have empty dominance frontiers", name);
    }
    for (int b = 0; b < s->n; b++) {
      if (queued[b]) {
        av_graph_mark_node(s->graph, b, "idle");
      }
    }
    placed += found;
  }
  av_set(s->t, "variable", av_null());
  return placed;
}

// Rename block b, tell the phis of its successors which name arrives from b, rename the blocks b
// immediately dominates, and then forget the names b introduced. Called on the entry, this walks
// the whole dominator tree.
static void rename_block(SsaBuilder *s, int b) {
  av_graph_mark_node(s->graph, b, "active");
  AvInts pushed = {0};
  for (int k = 0; k < s->phis[b].len; k++) {
    Phi *phi = &s->phis[b].items[k];
    phi->target = fresh(s, phi->variable);
    av_push(&pushed, phi->variable);
    av_grid_set_text(s->code, phi->row, 0, phi->target);
  }
  for (int k = 0; k < s->blocks[b].len; k++) {
    const Statement *statement = &s->blocks[b].items[k];
    const int row = s->first_row.items[b] + k;
    AvStrs tokens = {0};
    int reads = 0;
    for (int i = 0; i < statement->tokens.len; i++) {
      const char *token = statement->tokens.items[i];
      if (is_variable(token)) {
        const char *name = current(s, index_of(s, token));
        av_push(&tokens, name);
        reads++;
        av_grid_set_text(s->code, row, reads, name);
      } else {
        av_push(&tokens, token);
      }
    }
    const char *text = join(&tokens);
    if (statement->target[0] != '\0') {
      const int v = index_of(s, statement->target);
      const char *name = fresh(s, v);
      av_push(&pushed, v);
      av_grid_set_text(s->code, row, 0, name);
      text = av_format("%s = %s", name, text);
    }
    av_set(s->t, "in SSA form", av_str(text));
  }
  for (int k = 0; k < s->successors[b].len; k++) {
    const int succ = s->successors[b].items[k];
    const int position = av_ints_index(&s->predecessors[succ], b);
    if (s->phis[succ].len > 0) {
      av_graph_inspect(s->graph, b, succ);
    }
    for (int j = 0; j < s->phis[succ].len; j++) {
      Phi *phi = &s->phis[succ].items[j];
      phi->arguments[position] = current(s, phi->variable);
      av_grid_set_text(s->code, phi->row, 1 + position, phi->arguments[position]);
    }
  }
  for (int child = 1; child < s->n; child++) {
    if (s->idom[child] == b) {
      rename_block(s, child);
    }
  }
  for (int k = pushed.len - 1; k >= 0; k--) {
    s->stack[pushed.items[k]].len--;
  }
  av_graph_mark_node(s->graph, b, "visited");
}

// Run every step. Returns the number of phi functions placed.
static int build(SsaBuilder *s) {
  dominators(s);
  immediate_dominators(s);
  frontiers(s);
  const int placed = place_phis(s);
  rename_block(s, 0);
  av_set(s->t, "in SSA form", av_null());
  return placed;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Assigns the variable");
  av_legend(t, "target", "Gets a phi");
  av_legend(t, "visited", "Renamed");
  av_legend(t, "active", "Being renamed");
  AvGraph *graph = av_graph(t, "cfg", av_get(input, "cfg"), NULL);
  SsaBuilder builder;
  new_builder(&builder, graph, av_get(input, "blocks"), t);
  const int placed = build(&builder);
  if (placed == 0) {
    av_note(t, "No two definitions of a variable ever meet, so no phi was needed: every name is assigned once");
  } else {
    av_notef(t, "%d phi function%s placed: every name is now assigned exactly once", placed, placed == 1 ? "" : "s");
  }
}

ALGOVIZ_TOPIC("developer-tools/ssa-construction", run);
