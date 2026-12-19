// Register allocation: work out where each temporary of a piece of straight-line code is live, then
// fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
// interference graph.
#include "algoviz/topic.h"

// The mark that stands for each register.
static const char *const kRegisterStates[] = {"path", "tree", "pivot"};
enum { REGISTER_STATES = 3 };

// Temporaries start with a small letter. `return` is a keyword, and a name that ends with a bracket,
// such as `f(`, is a function.
static bool is_variable(const char *token) {
  const size_t n = strlen(token);
  return token[0] >= 'a' && token[0] <= 'z' && token[n - 1] != '(' && strcmp(token, "return") != 0;
}

// Tokens as source text: spaces between them, except inside the brackets of a call.
static const char *join(const AvStrs *tokens) {
  const char *text = "";
  for (int k = 0; k < tokens->len; k++) {
    const char *before = k > 0 ? tokens->items[k - 1] : "";
    if (k > 0 && before[strlen(before) - 1] != '(' && strcmp(tokens->items[k], ")") != 0 &&
        strcmp(tokens->items[k], ",") != 0) {
      text = av_format("%s ", text);
    }
    text = av_format("%s%s", text, tokens->items[k]);
  }
  return text;
}

static bool has(int set, int v) { return (set >> v & 1) != 0; }

// Straight-line code over temporaries, and k registers to keep them in.
//
// Every temporary is written before it is read. A temporary ends up in a register, or in -1 if it is
// spilled to memory.
typedef struct {
  AvTracer *t;
  int k;
  AvStrs names;
  AvInts target;  // the temporary each statement assigns, or -1
  AvInts *uses;   // the temporaries each statement reads
  int lines;
  int count;
  int *live_out;  // bit v is set when temporary v is needed after the statement
  int *start;     // first and last statement that mentions each temporary
  int *end;
  AvGrid *live;
  AvGrid *result;
} Allocator;

static int index_of(const Allocator *a, const char *name) {
  int k = 0;
  while (k < a->names.len && strcmp(a->names.items[k], name) != 0) {
    k++;
  }
  return k;
}

// Read the statements, number the temporaries in order of first assignment, and make the table that
// shows where each is live: one row for every statement, one column for every temporary.
static AvGrid *read_code(Allocator *a, const AvJson *code, int registers, AvTracer *t) {
  if (registers < 1 || registers > REGISTER_STATES) {
    av_fail("the number of registers must be from 1 to %d", REGISTER_STATES);
  }
  const int n = av_len(code);
  const char **labels = AV_NEW(const char *, n + 1);
  a->uses = AV_NEW(AvInts, n + 1);
  int number = 0;
  for (int s = 0; s < n; s++) {
    const AvJson *statement = av_at(code, s);
    AvInts reads = {0};
    AvStrs tokens = {0};
    const AvJson *expr = av_get(statement, "expr");
    for (int i = 0; i < av_len(expr); i++) {
      const char *token = av_at_str(expr, i);
      av_push(&tokens, token);
      if (is_variable(token)) {
        const int v = index_of(a, token);
        if (v == a->names.len) {
          av_fail("%s is read before it is written", token);
        }
        if (!av_ints_contains(&reads, v)) {
          av_push(&reads, v);
        }
      }
    }
    a->uses[s] = reads;
    const char *name = av_has(statement, "def") ? av_get_str(statement, "def") : "";
    if (name[0] != '\0' && index_of(a, name) == a->names.len) {
      av_push(&a->names, name);
    }
    av_push(&a->target, name[0] == '\0' ? -1 : index_of(a, name));
    number++;
    labels[s] = av_format("%d: %s%s%s", number, name, name[0] == '\0' ? "" : " = ", join(&tokens));
  }
  return av_table(t, "live", labels, n, a->names.items, a->names.len);
}

static void new_allocator(Allocator *a, const AvJson *code, int registers, AvTracer *t) {
  *a = (Allocator){0};
  a->t = t;
  a->k = registers;
  a->live = read_code(a, code, registers, t);
  const char *rows[] = {"linear scan", "colouring"};
  a->result = av_table(t, "registers", rows, 2, a->names.items, a->names.len);
  a->lines = a->target.len;
  a->count = a->names.len;
  a->live_out = AV_NEW(int, a->lines + 1);
  a->start = AV_NEW(int, a->count + 1);
  a->end = AV_NEW(int, a->count + 1);
  for (int v = 0; v < a->count; v++) {
    a->start[v] = -1;
    a->end[v] = -1;
  }
}

// Write where a temporary lives into the table of results.
static void show(Allocator *a, int row, int v, int reg) {
  if (reg == -1) {
    av_grid_set_text(a->result, row, v, "mem");
    av_grid_mark(a->result, row, v, "target");
  } else {
    av_grid_set_text(a->result, row, v, av_format("r%d", reg + 1));
    av_grid_mark(a->result, row, v, kRegisterStates[reg]);
  }
}

// Walk the code backwards. A temporary is live after a statement if a later statement reads it
// before any statement writes it again.
static void liveness(Allocator *a) {
  int live = 0;
  for (int line = a->lines - 1; line >= 0; line--) {
    a->live_out[line] = live;
    for (int v = 0; v < a->count; v++) {
      if (has(live, v)) {
        av_grid_mark(a->live, line, v, "done");
      }
    }
    const int target = a->target.items[line];
    if (target != -1) {
      live &= ~(1 << target);
      av_grid_set_text(a->live, line, target, "def");
    }
    for (int k = 0; k < a->uses[line].len; k++) {
      const int v = a->uses[line].items[k];
      live |= 1 << v;
      av_grid_set_text(a->live, line, v, v == target ? "both" : "use");
    }
  }
}

// Each temporary's interval: from the first statement that mentions it to the last. Linear scan
// keeps no more than this, so it cannot see a gap in which the value is not needed. Returns the
// number of cells that lie in such a gap.
static int intervals(Allocator *a) {
  for (int line = 0; line < a->lines; line++) {
    AvInts mentioned = av_ints_copy(&a->uses[line]);
    av_push(&mentioned, a->target.items[line]);
    for (int k = 0; k < mentioned.len; k++) {
      const int v = mentioned.items[k];
      if (v != -1) {
        if (a->start[v] == -1) {
          a->start[v] = line;
        }
        a->end[v] = line;
      }
    }
  }
  int holes = 0;
  for (int v = 0; v < a->count; v++) {
    for (int line = a->start[v]; line < a->end[v]; line++) {
      if (!has(a->live_out[line], v)) {
        av_grid_mark(a->live, line, v, "visited");
        holes++;
      }
    }
  }
  return holes;
}

typedef struct {
  int start;
  int v;
} ByStart;

static int compare_start(const void *x, const void *y) {
  const ByStart *a = x;
  const ByStart *b = y;
  return (a->start > b->start) - (a->start < b->start);
}

// Take the intervals in order of their start. `active` holds the intervals that occupy a register
// now, in order of their end. An interval that starts when every register is taken forces a spill:
// of itself or of the active interval that ends last, whichever ends later.
static int *linear_scan(Allocator *a) {
  ByStart *order = AV_NEW(ByStart, a->count + 1);
  for (int v = 0; v < a->count; v++) {
    order[v] = (ByStart){a->start[v], v};
  }
  av_sort(order, a->count, sizeof(ByStart), compare_start);
  int *reg = AV_NEW(int, a->count + 1);
  for (int v = 0; v < a->count; v++) {
    reg[v] = -1;
  }
  bool *is_free = AV_NEW(bool, a->k);
  for (int r = 0; r < a->k; r++) {
    is_free[r] = true;
  }
  AvInts active = {0};
  for (int o = 0; o < a->count; o++) {
    const int v = order[o].v;
    while (active.len > 0 && a->end[active.items[0]] <= a->start[v]) {
      is_free[reg[active.items[0]]] = true;  // its last use is here or earlier: the register is free
      av_remove(&active, 0);
    }
    if (active.len == a->k) {
      const int last = av_last(&active);
      if (a->end[last] > a->end[v]) {
        av_notef(a->t, "No register is free for %s: %s is needed for longer, so it is spilled and %s takes its register",
                 a->names.items[v], a->names.items[last], a->names.items[v]);
        reg[v] = reg[last];
        reg[last] = -1;
        show(a, 0, last, -1);
        active.len--;
      } else {
        av_notef(a->t, "No register is free for %s, and no active interval ends later than it does: %s is spilled",
                 a->names.items[v], a->names.items[v]);
      }
    } else {
      int r = 0;
      while (r < a->k && !is_free[r]) {
        r++;
      }
      reg[v] = r;
    }
    if (reg[v] != -1) {
      is_free[reg[v]] = false;
      int place = 0;
      while (place < active.len && a->end[active.items[place]] <= a->end[v]) {
        place++;
      }
      av_insert(&active, place, v);
    }
    show(a, 0, v, reg[v]);
    const char *held = "";
    for (int k = 0; k < active.len; k++) {
      held = av_format("%s%s%s", held, held[0] == '\0' ? "" : " ", a->names.items[active.items[k]]);
    }
    av_set(a->t, "active", av_str(held));
  }
  av_set(a->t, "active", av_null());
  return reg;
}

// The interference graph: two temporaries are joined when one is assigned while the other is live,
// so they cannot share a register.
static AvJson *interference(const Allocator *a) {
  AvInts pairs = {0};  // u, v, u, v, ...
  for (int line = 0; line < a->lines; line++) {
    const int d = a->target.items[line];
    for (int v = 0; v < a->count; v++) {
      if (d != -1 && v != d && has(a->live_out[line], v)) {
        const int lo = d < v ? d : v;
        const int hi = d < v ? v : d;
        bool known = false;
        for (int k = 0; k < pairs.len; k += 2) {
          known = known || (pairs.items[k] == lo && pairs.items[k + 1] == hi);
        }
        if (!known) {
          av_push(&pairs, lo);
          av_push(&pairs, hi);
        }
      }
    }
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(false));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int k = 0; k < a->names.len; k++) {
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(a->names.items[k]));
  }
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < pairs.len; k += 2) {
    av_json_push(edges, av_int_list(&pairs.items[k], 2));
  }
  return spec;
}

// Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
// neighbours get, a register will remain for it. If none is left, remove the one with the most
// neighbours and hope. Select: put them back in reverse order, each in the lowest register that none
// of its neighbours has; one that finds none is spilled.
static int *colour(Allocator *a, AvGraph *graph) {
  const int count = a->count;
  AvInts *neighbours = AV_NEW(AvInts, count + 1);
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    av_push(&neighbours[edge.u], edge.v);
    av_push(&neighbours[edge.v], edge.u);
  }
  int *degree = AV_NEW(int, count + 1);
  for (int v = 0; v < count; v++) {
    degree[v] = neighbours[v].len;
    av_graph_set_value(graph, v, degree[v]);
  }
  bool *removed = AV_NEW(bool, count + 1);
  AvStack *stack = av_stack(a->t, "stack", "interference");
  for (int round = 0; round < count; round++) {
    int pick = -1;
    for (int v = 0; v < count; v++) {
      if (!removed[v] && degree[v] < a->k) {
        pick = v;
        break;
      }
    }
    if (pick == -1) {
      for (int v = 0; v < count; v++) {
        if (!removed[v] && (pick == -1 || degree[v] > degree[pick])) {
          pick = v;
        }
      }
      av_graph_mark_node(graph, pick, "frontier");
      av_notef(a->t,
               "Every temporary left has as many neighbours as there are registers, or more: %s has the most, so it "
               "is removed in the hope that a register is left for it",
               a->names.items[pick]);
    }
    removed[pick] = true;
    av_stack_push(stack, pick);
    av_graph_mark_node(graph, pick, "rejected");
    for (int k = 0; k < neighbours[pick].len; k++) {
      const int u = neighbours[pick].items[k];
      if (!removed[u]) {
        degree[u]--;
        av_graph_set_value(graph, u, degree[u]);
      }
    }
  }
  int *reg = AV_NEW(int, count + 1);
  for (int v = 0; v < count; v++) {
    reg[v] = -1;
  }
  while (!av_stack_empty(stack)) {
    const int v = av_stack_pop(stack);
    bool *taken = AV_NEW(bool, a->k);
    for (int k = 0; k < av_graph_degree(graph, v); k++) {
      const int u = av_graph_neighbor(graph, v, k);
      if (!removed[u] && reg[u] != -1) {
        taken[reg[u]] = true;
      }
    }
    removed[v] = false;
    int spare = 0;
    while (spare < a->k && taken[spare]) {
      spare++;
    }
    if (spare < a->k) {
      reg[v] = spare;
      av_graph_mark_node(graph, v, kRegisterStates[reg[v]]);
    } else {
      av_graph_mark_node(graph, v, "target");
      av_notef(a->t, "No register is left for %s: its neighbours hold every one, so it is spilled", a->names.items[v]);
    }
    show(a, 1, v, reg[v]);
  }
  return reg;
}

static int spilled(const int *reg, int count) {
  int total = 0;
  for (int v = 0; v < count; v++) {
    if (reg[v] == -1) {
      total++;
    }
  }
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  const int k = (int)av_get_int(input, "registers");
  av_legend(t, "done", "Live after this line");
  av_legend(t, "visited", "In the interval, not live");
  av_legend(t, "rejected", "Removed from the graph");
  av_legend(t, "frontier", "May have to be spilled");
  av_legend(t, "target", "Spilled to memory");
  for (int r = 0; r < (k < REGISTER_STATES ? k : REGISTER_STATES); r++) {
    av_legend(t, kRegisterStates[r], av_format("In register r%d", r + 1));
  }
  av_set(t, "registers", av_int(k));
  Allocator allocator;
  new_allocator(&allocator, av_get(input, "code"), k, t);
  liveness(&allocator);
  const int holes = intervals(&allocator);
  if (holes > 0) {
    av_note(t,
            "Some intervals have gaps in which the value is not needed. Linear scan keeps the register "
            "through the gap; the interference graph does not join temporaries across it");
  }
  const int *scan = linear_scan(&allocator);
  AvGraph *graph = av_graph(t, "interference", interference(&allocator), NULL);
  const int *coloured = colour(&allocator, graph);
  av_set(t, "spilled by linear scan", av_int(spilled(scan, allocator.count)));
  av_set(t, "spilled by colouring", av_int(spilled(coloured, allocator.count)));
}

ALGOVIZ_TOPIC("developer-tools/register-allocation", run);
