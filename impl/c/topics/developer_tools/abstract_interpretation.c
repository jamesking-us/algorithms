// Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
// ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
// the ranges to prove that an array index stays in bounds.
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

#include "algoviz/topic.h"

enum { kInf = 1000000000 };  // a bound this large stands for infinity
enum { NOT_SHOWN = INT_MIN };  // a cell of the table that shows nothing yet

// A state holds lo and hi for each variable in turn: an array of 2 * (number of variables) ints. A
// missing state (no path is known to reach the block) is NULL.

// A bound as text.
static const char *bound(int value) {
  if (value >= kInf) {
    return "∞";
  }
  if (value <= -kInf) {
    return "-∞";
  }
  return av_format("%d", value);
}

static const char *interval(int lo, int hi) { return av_format("[%s, %s]", bound(lo), bound(hi)); }

static int clamp(int64_t value) {
  if (value > kInf) {
    value = kInf;
  }
  if (value < -kInf) {
    value = -kInf;
  }
  return (int)value;
}

static int min_int(int a, int b) { return b < a ? b : a; }
static int max_int(int a, int b) { return a < b ? b : a; }

// An assignment `target = tokens`, where the tokens are one operand or `operand + operand` or
// `operand - operand`, or an access a[target] to the array when there are no tokens.
typedef struct {
  bool access;
  const char *target;
  AvStrs tokens;
} Statement;
typedef AV_VEC(Statement) Statements;

// A condition `variable comparison constant` on an edge. An edge that is always taken has none.
typedef struct {
  bool present;
  const char *variable;
  const char *comparison;
  int constant;
} Guard;
typedef AV_VEC(Guard) Guards;

typedef struct {
  int u;
  int v;
} EdgePair;
typedef AV_VEC(EdgePair) EdgePairs;

typedef AV_VEC(const char *) Verdicts;

// A control-flow graph whose block 0 is the entry, the statements of each block and a guard on each
// edge. The state on entry to a block is missing while no path is known to reach it.
typedef struct {
  AvGraph *graph;
  AvTracer *t;
  int n;
  int length;
  bool widening;
  int max_visits;
  Statements *blocks;
  Guards guards;
  EdgePairs edges;
  AvStrs variables;
  bool *widen_at;
  AvInts entry_row;
  int *shown;  // [row * columns + column]
  int columns;
  AvGrid *table;
  int **into;
  int visits;
} IntervalAnalysis;

static int width(const IntervalAnalysis *a) { return 2 * a->variables.len; }

static int *copy_state(const IntervalAnalysis *a, const int *state) {
  int *out = AV_NEW(int, width(a) + 1);
  memcpy(out, state, sizeof(int) * (size_t)width(a));
  return out;
}

static bool same_state(const IntervalAnalysis *a, const int *x, const int *y) {
  return memcmp(x, y, sizeof(int) * (size_t)width(a)) == 0;
}

// The smallest state that covers both.
static int *join(const IntervalAnalysis *a, const int *x, const int *y) {
  int *out = AV_NEW(int, width(a) + 1);
  for (int k = 0; k < width(a); k += 2) {
    out[k] = min_int(x[k], y[k]);
    out[k + 1] = max_int(x[k + 1], y[k + 1]);
  }
  return out;
}

// A bound that has moved since last time is not followed step by step: it jumps to infinity.
static int *widen(const IntervalAnalysis *a, const int *old, const int *now) {
  int *out = AV_NEW(int, width(a) + 1);
  for (int k = 0; k < width(a); k += 2) {
    out[k] = now[k] >= old[k] ? old[k] : -kInf;
    out[k + 1] = now[k + 1] <= old[k + 1] ? old[k + 1] : kInf;
  }
  return out;
}

// Take back what widening gave away: an infinite bound is replaced by the recomputed one.
static int *narrow(const IntervalAnalysis *a, const int *old, const int *now) {
  int *out = AV_NEW(int, width(a) + 1);
  for (int k = 0; k < width(a); k += 2) {
    out[k] = old[k] == -kInf ? now[k] : old[k];
    out[k + 1] = old[k + 1] == kInf ? now[k + 1] : old[k + 1];
  }
  return out;
}

static void remember(IntervalAnalysis *a, const char *name) {
  if (!av_strs_contains(&a->variables, name)) {
    av_push(&a->variables, name);
  }
}

static int index_of(const IntervalAnalysis *a, const char *name) {
  int k = 0;
  while (k < a->variables.len && strcmp(a->variables.items[k], name) != 0) {
    k++;
  }
  return k;
}

// Read the program, write the guards on the edges, and make the table of ranges: a row for the entry
// of every block and for every statement, and two columns for every variable.
static AvGrid *make_table(IntervalAnalysis *a, AvGraph *graph, const AvJson *input, AvTracer *t) {
  const AvJson *blocks = av_get(input, "blocks");
  a->blocks = AV_NEW(Statements, av_len(blocks) + 1);
  for (int b = 0; b < av_len(blocks); b++) {
    const AvJson *block = av_at(blocks, b);
    for (int i = 0; i < av_len(block); i++) {
      const AvJson *item = av_at(block, i);
      Statement statement = {!av_has(item, "def"), NULL, {0}};
      statement.target = av_get_str(item, statement.access ? "index" : "def");
      remember(a, statement.target);
      if (!statement.access) {
        const AvJson *expr = av_get(item, "expr");
        for (int k = 0; k < av_len(expr); k++) {
          const char *token = av_at_str(expr, k);
          av_push(&statement.tokens, token);
          if (token[0] >= 'a' && token[0] <= 'z') {
            remember(a, token);
          }
        }
      }
      av_push(&a->blocks[b], statement);
    }
  }
  const AvJson *guards = av_get(input, "guards");
  for (int k = 0; k < av_len(guards); k++) {
    const AvJson *item = av_at(guards, k);
    Guard guard = {av_len(item) > 0, "", "", 0};
    if (guard.present) {
      guard.variable = av_at_str(item, 0);
      guard.comparison = av_at_str(item, 1);
      guard.constant = (int)av_at_int(item, 2);
      remember(a, guard.variable);
    }
    av_push(&a->guards, guard);
  }
  a->widen_at = AV_NEW(bool, a->n + 1);  // the blocks an edge leads back to: every loop passes through one
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    const Guard guard = a->guards.items[a->edges.len];
    av_push(&a->edges, (EdgePair){edge.u, edge.v});
    if (edge.u >= edge.v) {
      a->widen_at[edge.v] = true;
    }
    if (guard.present) {
      av_graph_label_edge(graph, edge.u, edge.v,
                          av_format("%s %s %d", guard.variable, guard.comparison, guard.constant));
    }
  }
  AvStrs labels = {0};
  for (int b = 0; b < a->n; b++) {
    av_push(&a->entry_row, labels.len);
    av_push(&labels, av_format("%s entry", av_graph_label(graph, b)));
    for (int k = 0; k < a->blocks[b].len; k++) {
      const Statement *statement = &a->blocks[b].items[k];
      if (statement->access) {
        av_push(&labels, av_format("a[%s] = 0", statement->target));
      } else {
        const char *text = "";
        for (int j = 0; j < statement->tokens.len; j++) {
          text = av_format("%s%s%s", text, text[0] == '\0' ? "" : " ", statement->tokens.items[j]);
        }
        av_push(&labels, av_format("%s = %s", statement->target, text));
      }
    }
  }
  const int ncolumns = 2 * a->variables.len;
  const char **columns = AV_NEW(const char *, ncolumns + 1);
  for (int v = 0; v < a->variables.len; v++) {
    columns[2 * v] = av_format("%s min", a->variables.items[v]);
    columns[2 * v + 1] = av_format("%s max", a->variables.items[v]);
  }
  a->columns = ncolumns;
  a->shown = AV_NEW(int, labels.len * ncolumns + 1);
  for (int k = 0; k < labels.len * ncolumns; k++) {
    a->shown[k] = NOT_SHOWN;
  }
  return av_table(t, "ranges", labels.items, labels.len, columns, ncolumns);
}

static void new_analysis(IntervalAnalysis *a, AvGraph *graph, const AvJson *input, AvTracer *t) {
  *a = (IntervalAnalysis){0};
  a->graph = graph;
  a->t = t;
  a->n = av_graph_size(graph);
  a->length = (int)av_get_int(input, "length");
  a->widening = av_get_bool(input, "widening");
  a->max_visits = (int)av_get_int(input, "max_visits");
  a->table = make_table(a, graph, input, t);
  a->into = AV_NEW(int *, a->n + 1);
}

// Write the range of variable v into a row of the table, if it is not there already.
static void show(IntervalAnalysis *a, int row, int v, const int *state) {
  for (int c = 2 * v; c <= 2 * v + 1; c++) {
    int *cell = &a->shown[row * a->columns + c];
    if (*cell != state[c]) {
      *cell = state[c];
      if (-kInf < state[c] && state[c] < kInf) {
        av_grid_set(a->table, row, c, state[c]);
      } else {
        av_grid_set_text(a->table, row, c, bound(state[c]));
      }
    }
  }
}

static void show_entry(IntervalAnalysis *a, int b) {
  for (int v = 0; v < a->variables.len; v++) {
    show(a, a->entry_row.items[b], v, a->into[b]);
  }
}

typedef struct {
  int lo;
  int hi;
} Range;

// The range of a variable, or the single value of a constant.
static Range operand(const IntervalAnalysis *a, const char *token, const int *state) {
  const int v = index_of(a, token);
  if (v < a->variables.len) {
    return (Range){state[2 * v], state[2 * v + 1]};
  }
  return (Range){atoi(token), atoi(token)};
}

// The range of `operand`, `operand + operand` or `operand - operand`.
static Range evaluate(const IntervalAnalysis *a, const AvStrs *tokens, const int *state) {
  const Range first = operand(a, tokens->items[0], state);
  if (tokens->len == 1) {
    return first;
  }
  Range other = operand(a, tokens->items[2], state);
  if (strcmp(tokens->items[1], "-") == 0) {
    other = (Range){-other.hi, -other.lo};
  } else if (strcmp(tokens->items[1], "+") != 0) {
    av_fail("unknown operator %s", tokens->items[1]);
  }
  const int lo = first.lo == -kInf || other.lo == -kInf ? -kInf : clamp((int64_t)first.lo + other.lo);
  const int hi = first.hi == kInf || other.hi == kInf ? kInf : clamp((int64_t)first.hi + other.hi);
  return (Range){lo, hi};
}

// The state at the end of block b, given the state at its start.
static int *transfer(IntervalAnalysis *a, int b, const int *start, bool visible) {
  int *state = copy_state(a, start);
  for (int k = 0; k < a->blocks[b].len; k++) {
    const Statement *statement = &a->blocks[b].items[k];
    const int v = index_of(a, statement->target);
    if (!statement->access) {
      const Range range = evaluate(a, &statement->tokens, state);
      state[2 * v] = range.lo;
      state[2 * v + 1] = range.hi;
    }
    if (visible) {
      show(a, a->entry_row.items[b] + 1 + k, v, state);
    }
  }
  return state;
}

// The part of a state in which a guard holds, or NULL if it holds nowhere in it.
static int *refine(const IntervalAnalysis *a, const int *state, const Guard *guard) {
  if (!guard->present) {
    return copy_state(a, state);
  }
  const int v = index_of(a, guard->variable);
  int lo = state[2 * v];
  int hi = state[2 * v + 1];
  if (strcmp(guard->comparison, "<") == 0) {
    hi = min_int(hi, guard->constant - 1);
  } else if (strcmp(guard->comparison, "<=") == 0) {
    hi = min_int(hi, guard->constant);
  } else if (strcmp(guard->comparison, ">") == 0) {
    lo = max_int(lo, guard->constant + 1);
  } else if (strcmp(guard->comparison, ">=") == 0) {
    lo = max_int(lo, guard->constant);
  } else {
    av_fail("unknown comparison %s", guard->comparison);
  }
  if (lo > hi) {
    return NULL;
  }
  int *out = copy_state(a, state);
  out[2 * v] = lo;
  out[2 * v + 1] = hi;
  return out;
}

// The first variable whose range differs between two states, in words.
static const char *describe(const IntervalAnalysis *a, const int *old, const int *now) {
  for (int v = 0; v < a->variables.len; v++) {
    if (old[2 * v] != now[2 * v] || old[2 * v + 1] != now[2 * v + 1]) {
      return av_format("%s grew from %s to %s", a->variables.items[v], interval(old[2 * v], old[2 * v + 1]),
                       interval(now[2 * v], now[2 * v + 1]));
    }
  }
  return "nothing changed";
}

// Push states along the edges until none changes. Returns false if that took more than the allowed
// number of block visits, in which case the states are not yet safe to use.
static bool analyse(IntervalAnalysis *a) {
  int *top = AV_NEW(int, width(a) + 1);  // nothing is known about any variable on entry
  for (int v = 0; v < a->variables.len; v++) {
    top[2 * v] = -kInf;
    top[2 * v + 1] = kInf;
  }
  a->into[0] = top;
  show_entry(a, 0);
  AvQueue *worklist = av_queue(a->t, "worklist", "cfg");
  bool *queued = AV_NEW(bool, a->n + 1);
  av_queue_push(worklist, 0);
  queued[0] = true;
  while (!av_queue_empty(worklist)) {
    if (a->visits == a->max_visits) {
      return false;
    }
    const int b = av_queue_pop(worklist);
    queued[b] = false;
    a->visits++;
    av_set(a->t, "block visits", av_int(a->visits));
    av_graph_mark_node(a->graph, b, "active");
    const int *out = transfer(a, b, a->into[b], true);
    for (int k = 0; k < a->edges.len; k++) {
      if (a->edges.items[k].u != b) {
        continue;
      }
      const int s = a->edges.items[k].v;
      const int *arriving = refine(a, out, &a->guards.items[k]);
      if (arriving == NULL) {
        continue;  // the guard cannot hold: nothing flows along this edge
      }
      int *merged = a->into[s] != NULL ? join(a, a->into[s], arriving) : copy_state(a, arriving);
      if (a->widening && a->widen_at[s] && a->into[s] != NULL) {
        int *widened = widen(a, a->into[s], merged);
        if (!same_state(a, widened, merged)) {
          av_notef(a->t, "%s at the loop header %s: widening sends the moving bound to infinity instead of following it",
                   describe(a, a->into[s], merged), av_graph_label(a->graph, s));
        }
        merged = widened;
      }
      if (a->into[s] == NULL || !same_state(a, merged, a->into[s])) {
        a->into[s] = merged;
        show_entry(a, s);
        if (!queued[s]) {
          queued[s] = true;
          av_queue_push(worklist, s);
        }
      }
    }
    av_graph_mark_node(a->graph, b, "visited");
  }
  return true;
}

// Recompute the entry state of every block once from its predecessors, in block order, and let the
// result replace infinite bounds. Returns how many blocks improved.
static int narrowing_pass(IntervalAnalysis *a) {
  int improved = 0;
  for (int b = 1; b < a->n; b++) {
    if (a->into[b] == NULL) {
      continue;
    }
    int *recomputed = NULL;
    for (int k = 0; k < a->edges.len; k++) {
      const int p = a->edges.items[k].u;
      if (a->edges.items[k].v == b && a->into[p] != NULL) {
        const int *arriving = refine(a, transfer(a, p, a->into[p], false), &a->guards.items[k]);
        if (arriving != NULL) {
          recomputed = recomputed != NULL ? join(a, recomputed, arriving) : copy_state(a, arriving);
        }
      }
    }
    if (recomputed == NULL) {
      continue;
    }
    int *narrowed = narrow(a, a->into[b], recomputed);
    if (!same_state(a, narrowed, a->into[b])) {
      improved++;
      av_graph_mark_node(a->graph, b, "active");
      a->into[b] = narrowed;
      show_entry(a, b);
      av_graph_mark_node(a->graph, b, "visited");
    }
  }
  for (int b = 0; b < a->n; b++) {
    if (a->into[b] != NULL) {
      transfer(a, b, a->into[b], true);
    }
  }
  return improved;
}

// Decide every array access: "safe" if the whole range of the index is inside the array, "alarm" if
// some of it is outside, "unreached" if no path gets to the access.
static Verdicts check(IntervalAnalysis *a) {
  Verdicts verdicts = {0};
  for (int b = 0; b < a->n; b++) {
    int *state = a->into[b] != NULL ? copy_state(a, a->into[b]) : NULL;
    for (int k = 0; k < a->blocks[b].len; k++) {
      const Statement *statement = &a->blocks[b].items[k];
      const int row = a->entry_row.items[b] + 1 + k;
      if (state == NULL) {
        if (statement->access) {
          av_push(&verdicts, "unreached");
        }
        continue;
      }
      const int v = index_of(a, statement->target);
      if (!statement->access) {
        const Range range = evaluate(a, &statement->tokens, state);
        state[2 * v] = range.lo;
        state[2 * v + 1] = range.hi;
        continue;
      }
      const int lo = state[2 * v];
      const int hi = state[2 * v + 1];
      const bool safe = lo >= 0 && hi <= a->length - 1;
      av_push(&verdicts, safe ? "safe" : "alarm");
      av_grid_mark(a->table, row, 2 * v, safe ? "done" : "target");
      av_grid_mark(a->table, row, 2 * v + 1, safe ? "done" : "target");
      if (!safe) {
        av_notef(a->t, "a[%s] in %s: %s may be anywhere in %s, and the array has elements 0 to %d", statement->target,
                 av_graph_label(a->graph, b), statement->target, interval(lo, hi), a->length - 1);
      }
    }
  }
  return verdicts;
}

static int count_verdicts(const Verdicts *verdicts, const char *wanted) {
  int total = 0;
  for (int k = 0; k < verdicts->len; k++) {
    if (strcmp(verdicts->items[k], wanted) == 0) {
      total++;
    }
  }
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Index proved in bounds");
  av_legend(t, "target", "Index may be out of bounds");
  av_set(t, "array length", av_json(av_get(input, "length")));
  AvGraph *graph = av_graph(t, "cfg", av_get(input, "cfg"), NULL);
  IntervalAnalysis *analysis = AV_NEW(IntervalAnalysis, 1);
  new_analysis(analysis, graph, input, t);
  if (!analyse(analysis)) {
    av_notef(t,
             "Gave up after %d block visits with the ranges still growing: nothing is proved. Without widening the "
             "analysis needs as many rounds as the loop itself",
             analysis->visits);
    return;
  }
  if (!analysis->widening) {
    const Verdicts verdicts = check(analysis);
    av_notef(t,
             "The ranges stopped changing after %d block visits, with no widening and so nothing to narrow. Accesses "
             "proved in bounds: %d of %d",
             analysis->visits, count_verdicts(&verdicts, "safe"), verdicts.len);
    return;
  }
  const Verdicts first = check(analysis);
  if (count_verdicts(&first, "alarm") > 0) {
    av_note(t, "Widening may have thrown away more than it had to: one narrowing pass, then the check again");
  } else {
    av_note(t, "Every access is proved already. One narrowing pass tightens the infinite bounds all the same");
  }
  narrowing_pass(analysis);
  const Verdicts verdicts = check(analysis);
  av_notef(t, "After %d block visits and one narrowing pass: %d of %d accesses proved in bounds, %d reported",
           analysis->visits, count_verdicts(&verdicts, "safe"), verdicts.len, count_verdicts(&verdicts, "alarm"));
}

ALGOVIZ_TOPIC("developer-tools/abstract-interpretation", run);
