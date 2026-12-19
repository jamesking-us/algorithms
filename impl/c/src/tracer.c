// The C tracer library: traced structures that write trace events (spec/trace-v1.md).
//
// Each event's fields are written in the same order as the Python tracer writes them.
#include "algoviz/tracer.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "algoviz/memory.h"

typedef struct {
  const char *id;
  const char *kind;
} Claim;

struct AvTracer {
  FILE *out;
  bool paused;
  AV_VEC(Claim) claims;  // the kind of structure each id names
};

// The end of an event's fields.
#define END ((const char *)NULL)

static bool recording(const AvTracer *t) { return t->out != NULL && !t->paused; }

// Write one event: emit(t, line, "array.get", "id", av_str(id), "i", av_int(i), END).
static void emit(AvTracer *t, int line, const char *op, ...) {
  if (!recording(t)) return;
  FILE *out = t->out;
  fputs("{\"op\":", out);
  av_write_string(out, op);
  va_list args;
  va_start(args, op);
  const char *key;
  while ((key = va_arg(args, const char *)) != NULL) {
    AvValue value = va_arg(args, AvValue);
    putc(',', out);
    av_write_string(out, key);
    putc(':', out);
    av_write_value(out, value);
  }
  va_end(args);
  fprintf(out, ",\"line\":%d}\n", line);
}

// The player draws one view per id: a second kind of structure under the same id would replace the
// first on screen. As in Python, the check is made whenever the tracer writes, even when paused.
static const char *claim(AvTracer *t, const char *id, const char *kind) {
  if (t->out != NULL) {
    for (int k = 0; k < t->claims.len; k++) {
      if (strcmp(t->claims.items[k].id, id) == 0) {
        if (strcmp(t->claims.items[k].kind, kind) != 0) {
          av_fail("id '%s' is already used by a %s", id, t->claims.items[k].kind);
        }
        return t->claims.items[k].id;
      }
    }
  }
  const char *copy = av_strdup(id);
  if (t->out != NULL) av_push(&t->claims, (Claim){copy, kind});
  return copy;
}

static void check_index(int i, int size, const char *what) {
  if (i < 0 || i >= size) av_fail("%s %d is out of range (size %d)", what, i, size);
}

// -- the tracer ---------------------------------------------------------------------------

AvTracer *av_tracer_new(FILE *out) {
  AvTracer *t = av_alloc(sizeof(AvTracer));
  t->out = out;
  return t;
}

AvTracer *av_tracer_none(void) { return av_tracer_new(NULL); }

bool av_enabled(const AvTracer *t) { return t->out != NULL; }

void av_header(AvTracer *t, const char *topic, const char *input) {
  if (t->out == NULL) return;
  fputs("{\"trace\":1,\"topic\":", t->out);
  av_write_string(t->out, topic);
  fputs(",\"input\":", t->out);
  av_write_string(t->out, input);
  fputs(",\"lang\":\"c\"}\n", t->out);
}

void av_pause(AvTracer *t) { t->paused = true; }
void av_resume(AvTracer *t) { t->paused = false; }

void av_note_(AvTracer *t, const char *text, int line) { emit(t, line, "note", "text", av_str(text), END); }

void av_notef_(AvTracer *t, int line, const char *format, ...) {
  if (!recording(t)) return;
  va_list args;
  va_start(args, format);
  va_list again;
  va_copy(again, args);
  int n = vsnprintf(NULL, 0, format, args);
  va_end(args);
  char *text = av_alloc((size_t)n + 1);
  vsnprintf(text, (size_t)n + 1, format, again);
  va_end(again);
  emit(t, line, "note", "text", av_str(text), END);
}

void av_legend_(AvTracer *t, const char *state, const char *name, int line) {
  emit(t, line, "legend", "state", av_str(state), "name", av_str(name), END);
}

void av_set_(AvTracer *t, const char *name, AvValue value, int line) {
  emit(t, line, "var", "name", av_str(name), "value", value, END);
}

void av_enter_(AvTracer *t, const char *name, const AvArg *args, int count, int line) {
  if (!recording(t)) return;
  AvJson *object = av_json_object();
  for (int k = 0; k < count; k++) av_json_put(object, args[k].name, args[k].value);
  emit(t, line, "call", "name", av_str(name), "args", av_json(object), END);
}

void av_exit_(AvTracer *t, int line) { emit(t, line, "return", END); }

// -- array --------------------------------------------------------------------------------

struct AvArray {
  AvTracer *t;
  const char *id;
  int *a;
  int n;
};

AvArray *av_array_(AvTracer *t, const char *id, const int *values, int n, const char *layout,
                   const char *const *labels, int line) {
  AvArray *a = av_alloc(sizeof(AvArray));
  a->t = t;
  a->id = claim(t, id, "array");
  a->n = n;
  a->a = AV_NEW(int, n + 1);
  if (n > 0) memcpy(a->a, values, sizeof(int) * (size_t)n);
  if (labels != NULL) {
    emit(t, line, "array.new", "id", av_str(id), "values", av_int_list(a->a, n), "labels", av_str_list(labels, n), END);
  } else if (layout != NULL) {
    emit(t, line, "array.new", "id", av_str(id), "values", av_int_list(a->a, n), "layout", av_str(layout), END);
  } else {
    emit(t, line, "array.new", "id", av_str(id), "values", av_int_list(a->a, n), END);
  }
  return a;
}

AvArray *av_array_json_(AvTracer *t, const char *id, const AvJson *values, int line) {
  return av_array_(t, id, av_as_ints(values), av_len(values), NULL, NULL, line);
}

int av_array_size(const AvArray *a) { return a->n; }

int av_array_peek(const AvArray *a, int i) {
  check_index(i, a->n, "array index");
  return a->a[i];
}

const int *av_array_values(const AvArray *a) { return a->a; }

int av_array_get_(AvArray *a, int i, int line) {
  check_index(i, a->n, "array index");
  emit(a->t, line, "array.get", "id", av_str(a->id), "i", av_int(i), END);
  return a->a[i];
}

void av_array_set_(AvArray *a, int i, int value, int line) {
  check_index(i, a->n, "array index");
  a->a[i] = value;
  emit(a->t, line, "array.set", "id", av_str(a->id), "i", av_int(i), "value", av_int(value), END);
}

bool av_array_less_(AvArray *a, int i, int j, int line) {
  check_index(i, a->n, "array index");
  check_index(j, a->n, "array index");
  emit(a->t, line, "array.compare", "id", av_str(a->id), "i", av_int(i), "j", av_int(j), END);
  return a->a[i] < a->a[j];
}

void av_array_swap_(AvArray *a, int i, int j, int line) {
  check_index(i, a->n, "array index");
  check_index(j, a->n, "array index");
  int swap = a->a[i];
  a->a[i] = a->a[j];
  a->a[j] = swap;
  emit(a->t, line, "array.swap", "id", av_str(a->id), "i", av_int(i), "j", av_int(j), END);
}

void av_array_mark_(AvArray *a, int i, const char *state, int line) {
  emit(a->t, line, "array.mark", "id", av_str(a->id), "i", av_int(i), "state", av_str(state), END);
}

void av_array_range_(AvArray *a, const char *name, int lo, int hi, int line) {
  emit(a->t, line, "array.range", "id", av_str(a->id), "name", av_str(name), "lo", av_int(lo), "hi", av_int(hi), END);
}

void av_array_pointer_(AvArray *a, const char *name, int i, int line) {
  emit(a->t, line, "array.pointer", "id", av_str(a->id), "name", av_str(name), "i", av_int(i), END);
}

void av_array_extent_(AvArray *a, int size, int capacity, int line) {
  emit(a->t, line, "array.extent", "id", av_str(a->id), "size", av_int(size), "capacity", av_int(capacity), END);
}

// -- graph --------------------------------------------------------------------------------

typedef struct {
  int u;
  int v;
  double weight;
} Weight;

struct AvGraph {
  AvTracer *t;
  const char *id;
  bool directed;
  AvStrs labels;
  AV_VEC(AvInts) adj;
  AV_VEC(AvEdge) edges;
  AV_VEC(Weight) weights;  // the weight of (u, v), as a map: the last edge added between them wins
};

static Weight *find_weight(const AvGraph *g, int u, int v) {
  for (int k = 0; k < g->weights.len; k++) {
    if (g->weights.items[k].u == u && g->weights.items[k].v == v) return &g->weights.items[k];
  }
  return NULL;
}

static void put_weight(AvGraph *g, int u, int v, double weight) {
  Weight *found = find_weight(g, u, v);
  if (found != NULL) found->weight = weight;
  else av_push(&g->weights, (Weight){u, v, weight});
}

static void drop_weight(AvGraph *g, int u, int v) {
  Weight *found = find_weight(g, u, v);
  if (found != NULL) av_remove(&g->weights, (int)(found - g->weights.items));
}

static void check_node(const AvGraph *g, int node) { check_index(node, g->labels.len, "graph node"); }

static void link_edge(AvGraph *g, int u, int v, double weight) {
  check_node(g, u);
  check_node(g, v);
  av_push(&g->edges, (AvEdge){u, v, weight});
  av_push(&g->adj.items[u], v);
  put_weight(g, u, v, weight);
  if (!g->directed) {
    av_push(&g->adj.items[v], u);
    put_weight(g, v, u, weight);
  }
}

static const char *label_text(const AvJson *label) {
  if (label->kind == AV_JSON_STRING) return label->string;
  if (label->kind == AV_JSON_INT) return av_format("%lld", label->integer);
  av_fail("a node label must be a string");
}

AvGraph *av_graph_(AvTracer *t, const char *id, const AvJson *spec, const char *layout, int line) {
  AvGraph *g = av_alloc(sizeof(AvGraph));
  g->t = t;
  g->id = claim(t, id, "graph");
  g->directed = av_get(spec, "directed")->kind == AV_JSON_BOOL && av_get_bool(spec, "directed");
  const AvJson *nodes = av_get(spec, "nodes");
  AvJson *shown_nodes = av_json_array();
  for (int k = 0; k < av_len(nodes); k++) {
    const AvJson *node = av_at(nodes, k);
    av_push(&g->labels, label_text(av_get(node, "label")));
    av_push(&g->adj, (AvInts){0});
    AvJson *shown = av_json_push(shown_nodes, av_json(av_json_object()));
    av_json_put(shown, "label", av_json(av_get(node, "label")));
    av_json_put(shown, "x", av_json(av_get(node, "x")));
    av_json_put(shown, "y", av_json(av_get(node, "y")));
  }
  const AvJson *edges = av_get(spec, "edges");
  AvJson *shown_edges = av_json_array();
  for (int k = 0; k < av_len(edges); k++) {
    const AvJson *edge = av_at(edges, k);
    int u = (int)av_at_int(edge, 0);
    int v = (int)av_at_int(edge, 1);
    AvValue w = av_len(edge) > 2 ? av_json(av_at(edge, 2)) : av_int(1);
    link_edge(g, u, v, av_len(edge) > 2 ? av_at_real(edge, 2) : 1.0);
    AvJson *shown = av_json_push(shown_edges, av_json(av_json_array()));
    av_json_push(shown, av_int(u));
    av_json_push(shown, av_int(v));
    av_json_push(shown, w);
  }
  if (layout != NULL) {
    emit(t, line, "graph.new", "id", av_str(id), "directed", av_bool(g->directed), "nodes", av_json(shown_nodes),
         "edges", av_json(shown_edges), "layout", av_str(layout), END);
  } else {
    emit(t, line, "graph.new", "id", av_str(id), "directed", av_bool(g->directed), "nodes", av_json(shown_nodes),
         "edges", av_json(shown_edges), END);
  }
  return g;
}

AvGraph *av_empty_graph_(AvTracer *t, const char *id, bool directed, const char *layout, int line) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(directed));
  av_json_put(spec, "nodes", av_json(av_json_array()));
  av_json_put(spec, "edges", av_json(av_json_array()));
  return av_graph_(t, id, spec, layout, line);
}

int av_graph_size(const AvGraph *g) { return g->labels.len; }
bool av_graph_directed(const AvGraph *g) { return g->directed; }

const char *av_graph_label(const AvGraph *g, int node) {
  check_node(g, node);
  return g->labels.items[node];
}

double av_graph_weight(const AvGraph *g, int u, int v) {
  const Weight *found = find_weight(g, u, v);
  if (found == NULL) av_fail("there is no edge %d-%d", u, v);
  return found->weight;
}

int av_graph_edge_count(const AvGraph *g) { return g->edges.len; }

AvEdge av_graph_edge(const AvGraph *g, int k) {
  check_index(k, g->edges.len, "edge");
  return g->edges.items[k];
}

int av_graph_degree(const AvGraph *g, int u) {
  check_node(g, u);
  return g->adj.items[u].len;
}

int av_graph_peek_neighbor(const AvGraph *g, int u, int k) {
  check_index(k, av_graph_degree(g, u), "neighbour");
  return g->adj.items[u].items[k];
}

int av_graph_neighbor_(AvGraph *g, int u, int k, int line) {
  int v = av_graph_peek_neighbor(g, u, k);
  emit(g->t, line, "graph.inspect", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), END);
  return v;
}

void av_graph_inspect_(AvGraph *g, int u, int v, int line) {
  emit(g->t, line, "graph.inspect", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), END);
}

void av_graph_mark_node_(AvGraph *g, int node, const char *state, int line) {
  emit(g->t, line, "graph.node", "id", av_str(g->id), "node", av_int(node), "state", av_str(state), END);
}

void av_graph_mark_edge_(AvGraph *g, int u, int v, const char *state, int line) {
  emit(g->t, line, "graph.edge", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), "state", av_str(state), END);
}

void av_graph_set_value_(AvGraph *g, int node, double value, int line) {
  emit(g->t, line, "graph.value", "id", av_str(g->id), "node", av_int(node), "value", av_real(value), END);
}

void av_graph_clear_value_(AvGraph *g, int node, int line) {
  emit(g->t, line, "graph.value", "id", av_str(g->id), "node", av_int(node), "value", av_null(), END);
}

static bool same_edge(const AvGraph *g, AvEdge e, int u, int v) {
  return (e.u == u && e.v == v) || (!g->directed && e.u == v && e.v == u);
}

void av_graph_set_weight_(AvGraph *g, int u, int v, double weight, int line) {
  put_weight(g, u, v, weight);
  if (!g->directed) put_weight(g, v, u, weight);
  for (int k = 0; k < g->edges.len; k++) {
    if (same_edge(g, g->edges.items[k], u, v)) {
      g->edges.items[k].weight = weight;
      break;
    }
  }
  emit(g->t, line, "graph.weight", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), "weight", av_real(weight), END);
}

void av_graph_label_edge_(AvGraph *g, int u, int v, const char *text, int line) {
  emit(g->t, line, "graph.label", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), "text", av_str(text), END);
}

int av_graph_add_node_(AvGraph *g, const char *label, bool has_xy, double x, double y, int line) {
  av_push(&g->labels, av_strdup(label));
  av_push(&g->adj, (AvInts){0});
  int node = g->labels.len - 1;
  emit(g->t, line, "graph.add_node", "id", av_str(g->id), "node", av_int(node), "label", av_str(label), "x",
       has_xy ? av_real(x) : av_null(), "y", has_xy ? av_real(y) : av_null(), END);
  return node;
}

void av_graph_add_edge_(AvGraph *g, int u, int v, double weight, int line) {
  link_edge(g, u, v, weight);
  emit(g->t, line, "graph.add_edge", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), "weight", av_real(weight),
       END);
}

static void unlink_neighbor(AvGraph *g, int from, int to) {
  AvInts *list = &g->adj.items[from];
  av_remove(list, av_ints_index(list, to));
}

void av_graph_remove_edge_(AvGraph *g, int u, int v, int line) {
  int found = -1;
  for (int k = 0; k < g->edges.len && found < 0; k++) {
    if (same_edge(g, g->edges.items[k], u, v)) found = k;
  }
  if (found < 0) av_fail("there is no edge %d-%d", u, v);
  AvEdge edge = g->edges.items[found];
  av_remove(&g->edges, found);
  unlink_neighbor(g, edge.u, edge.v);
  if (!g->directed) unlink_neighbor(g, edge.v, edge.u);
  bool remaining = false;
  for (int k = 0; k < g->edges.len; k++) remaining = remaining || same_edge(g, g->edges.items[k], u, v);
  if (!remaining) {
    drop_weight(g, u, v);
    if (!g->directed) drop_weight(g, v, u);
  }
  emit(g->t, line, "graph.remove_edge", "id", av_str(g->id), "u", av_int(u), "v", av_int(v), END);
}

// -- grid ---------------------------------------------------------------------------------

struct AvGrid {
  AvTracer *t;
  const char *id;
  int rows;
  int cols;
  bool labelled_rows;
  AV_VEC(bool) wall;
  AvInts v;
  AvReals real;
};

static AvGrid *new_grid(AvTracer *t, const char *id, int rows, int cols, bool labelled_rows) {
  AvGrid *g = av_alloc(sizeof(AvGrid));
  g->t = t;
  g->id = claim(t, id, "grid");
  g->rows = rows;
  g->cols = cols;
  g->labelled_rows = labelled_rows;
  for (int k = 0; k < rows * cols; k++) {
    av_push(&g->wall, false);
    av_push(&g->v, 0);
    av_push(&g->real, 0.0);
  }
  return g;
}

static int grid_index(const AvGrid *g, int r, int c) {
  if (r < 0 || r >= g->rows || c < 0 || c >= g->cols) {
    av_fail("cell (%d, %d) is outside the %d x %d grid '%s'", r, c, g->rows, g->cols, g->id);
  }
  return r * g->cols + c;
}

AvGrid *av_grid_(AvTracer *t, const char *id, const AvJson *spec, int line) {
  const AvJson *cells = av_get(spec, "cells");
  const AvJson *values = av_get(spec, "values");
  const AvJson *row_labels = av_get(spec, "row_labels");
  const AvJson *col_labels = av_get(spec, "col_labels");
  int rows;
  int cols;
  if (!av_is_null(cells)) {
    rows = av_len(cells);
    cols = (int)strlen(av_at_str(cells, 0));
  } else if (!av_is_null(values)) {
    rows = av_len(values);
    cols = av_len(av_at(values, 0));
  } else {
    rows = av_len(row_labels);
    cols = av_len(col_labels);
  }
  AvGrid *g = new_grid(t, id, rows, cols, !av_is_null(row_labels));
  AvJson *walls = av_json_array();
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (!av_is_null(cells) && av_at_str(cells, r)[c] == '#') {
        g->wall.items[r * cols + c] = true;
        av_json_push(walls, av_int_list((int[]){r, c}, 2));
      }
      if (!av_is_null(values) && !av_is_null(av_at(av_at(values, r), c))) {
        const AvJson *value = av_at(av_at(values, r), c);
        g->v.items[r * cols + c] = (int)av_as_int(value);
        g->real.items[r * cols + c] = av_as_real(value);
      }
    }
  }
  emit(t, line, "grid.new", "id", av_str(id), "rows", av_int(rows), "cols", av_int(cols), "walls", av_json(walls),
       "values", av_json(values), "row_labels", av_json(row_labels), "col_labels", av_json(col_labels), END);
  return g;
}

AvGrid *av_table_(AvTracer *t, const char *id, const char *const *row_labels, int nrows, const char *const *col_labels,
                  int ncols, int line) {
  AvGrid *g = new_grid(t, id, nrows, ncols, row_labels != NULL);
  emit(t, line, "grid.new", "id", av_str(id), "rows", av_int(nrows), "cols", av_int(ncols), "walls",
       av_int_list(NULL, 0), "values", av_null(), "row_labels", row_labels ? av_str_list(row_labels, nrows) : av_null(),
       "col_labels", col_labels ? av_str_list(col_labels, ncols) : av_null(), END);
  return g;
}

int av_grid_rows(const AvGrid *g) { return g->rows; }
int av_grid_cols(const AvGrid *g) { return g->cols; }
int av_grid_size(const AvGrid *g) { return g->rows * g->cols; }
int av_grid_cell(const AvGrid *g, int r, int c) { return r * g->cols + c; }
int av_grid_row(const AvGrid *g, int cell) { return cell / g->cols; }
int av_grid_col(const AvGrid *g, int cell) { return cell % g->cols; }
bool av_grid_is_wall(const AvGrid *g, int r, int c) { return g->wall.items[grid_index(g, r, c)]; }
int av_grid_value(const AvGrid *g, int r, int c) { return g->v.items[grid_index(g, r, c)]; }
double av_grid_real_value(const AvGrid *g, int r, int c) { return g->real.items[grid_index(g, r, c)]; }

// The open cells above, right of, below and left of `cell`; returns how many.
static int open_neighbors(const AvGrid *g, int cell, int out[4]) {
  static const int steps[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
  int count = 0;
  for (int k = 0; k < 4; k++) {
    int r = av_grid_row(g, cell) + steps[k][0];
    int c = av_grid_col(g, cell) + steps[k][1];
    if (r >= 0 && r < g->rows && c >= 0 && c < g->cols && !g->wall.items[r * g->cols + c]) out[count++] = r * g->cols + c;
  }
  return count;
}

int av_grid_neighbor_count(const AvGrid *g, int cell) {
  int open[4];
  return open_neighbors(g, cell, open);
}

int av_grid_neighbor_(AvGrid *g, int cell, int k, int line) {
  int open[4];
  int count = open_neighbors(g, cell, open);
  check_index(k, count, "grid neighbour");
  emit(g->t, line, "grid.inspect", "id", av_str(g->id), "r", av_int(av_grid_row(g, open[k])), "c",
       av_int(av_grid_col(g, open[k])), END);
  return open[k];
}

int av_grid_get_(AvGrid *g, int r, int c, int line) {
  int index = grid_index(g, r, c);
  emit(g->t, line, "grid.get", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), END);
  return g->v.items[index];
}

void av_grid_set_(AvGrid *g, int r, int c, int value, int line) {
  int index = grid_index(g, r, c);
  g->v.items[index] = value;
  g->real.items[index] = value;
  emit(g->t, line, "grid.set", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), "value", av_int(value), END);
}

void av_grid_clear_(AvGrid *g, int r, int c, int line) {
  int index = grid_index(g, r, c);
  g->v.items[index] = 0;
  g->real.items[index] = 0.0;
  emit(g->t, line, "grid.set", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), "value", av_null(), END);
}

double av_grid_get_real_(AvGrid *g, int r, int c, int line) {
  int index = grid_index(g, r, c);
  emit(g->t, line, "grid.get", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), END);
  return g->real.items[index];
}

void av_grid_set_real_(AvGrid *g, int r, int c, double value, int line) {
  int index = grid_index(g, r, c);
  g->real.items[index] = value;
  g->v.items[index] = (int)value;
  emit(g->t, line, "grid.set", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), "value", av_real(value), END);
}

void av_grid_set_text_(AvGrid *g, int r, int c, const char *text, int line) {
  int index = grid_index(g, r, c);
  g->v.items[index] = 0;
  g->real.items[index] = 0.0;
  emit(g->t, line, "grid.text", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), "text", av_str(text), END);
}

void av_grid_mark_(AvGrid *g, int r, int c, const char *state, int line) {
  emit(g->t, line, "grid.mark", "id", av_str(g->id), "r", av_int(r), "c", av_int(c), "state", av_str(state), END);
}

int av_grid_add_row_(AvGrid *g, const char *label, int line) {
  if ((label != NULL) != g->labelled_rows) av_fail("a new row needs a label exactly when the table has row labels");
  for (int c = 0; c < g->cols; c++) {
    av_push(&g->wall, false);
    av_push(&g->v, 0);
    av_push(&g->real, 0.0);
  }
  g->rows++;
  emit(g->t, line, "grid.add_row", "id", av_str(g->id), "label", av_str(label), END);
  return g->rows - 1;
}

// -- linked nodes -------------------------------------------------------------------------

struct AvNodes {
  AvTracer *t;
  const char *id;
  int count;
};

typedef struct {
  const char *field;
  AvNode *to;
} Link;

struct AvNode {
  AvNodes *pool;
  int id;
  int value;
  AV_VEC(Link) links;
  AvInts keys;
  AV_VEC(AvNode *) children;
};

AvNodes *av_nodes_(AvTracer *t, const char *id, const char *layout, int line) {
  AvNodes *nodes = av_alloc(sizeof(AvNodes));
  nodes->t = t;
  nodes->id = claim(t, id, "nodes");
  emit(t, line, "nodes.new", "id", av_str(id), "layout", av_str(layout), END);
  return nodes;
}

static AvNode *new_node(AvNodes *nodes, int value) {
  AvNode *n = av_alloc(sizeof(AvNode));
  n->pool = nodes;
  n->id = nodes->count++;
  n->value = value;
  return n;
}

static AvValue node_id(const AvNode *n) { return n == NULL ? av_null() : av_int(n->id); }

AvNode *av_nodes_create_(AvNodes *nodes, int value, const char *label, int line) {
  AvNode *n = new_node(nodes, value);
  emit(nodes->t, line, "nodes.add", "id", av_str(nodes->id), "node", av_int(n->id), "value", av_int(value), "label",
       av_str(label), END);
  return n;
}

AvNode *av_nodes_create_keys_(AvNodes *nodes, const int *keys, int count, int line) {
  AvNode *n = new_node(nodes, 0);
  for (int k = 0; k < count; k++) av_push(&n->keys, keys[k]);
  emit(nodes->t, line, "nodes.add", "id", av_str(nodes->id), "node", av_int(n->id), "keys",
       av_int_list(n->keys.items, n->keys.len), END);
  return n;
}

void av_nodes_free_(AvNodes *nodes, AvNode *node, int line) {
  emit(nodes->t, line, "nodes.free", "id", av_str(nodes->id), "node", av_int(node->id), END);
}

void av_nodes_pointer_(AvNodes *nodes, const char *name, AvNode *node, int line) {
  emit(nodes->t, line, "nodes.pointer", "id", av_str(nodes->id), "name", av_str(name), "node", node_id(node), END);
}

void av_nodes_drop_(AvNodes *nodes, const char *name, int line) {
  emit(nodes->t, line, "nodes.drop", "id", av_str(nodes->id), "name", av_str(name), END);
}

int av_node_id(const AvNode *n) { return n->id; }
int av_node_peek(const AvNode *n) { return n->value; }

AvNode *av_node_child(const AvNode *n, const char *field) {
  for (int k = 0; k < n->links.len; k++) {
    if (strcmp(n->links.items[k].field, field) == 0) return n->links.items[k].to;
  }
  return NULL;
}

AvNode *av_node_next(const AvNode *n) { return av_node_child(n, "next"); }
AvNode *av_node_prev(const AvNode *n) { return av_node_child(n, "prev"); }
AvNode *av_node_left(const AvNode *n) { return av_node_child(n, "left"); }
AvNode *av_node_right(const AvNode *n) { return av_node_child(n, "right"); }
AvNode *av_node_parent(const AvNode *n) { return av_node_child(n, "parent"); }
int av_node_key_count(const AvNode *n) { return n->keys.len; }

int av_node_peek_key(const AvNode *n, int i) {
  check_index(i, n->keys.len, "key");
  return n->keys.items[i];
}

const int *av_node_keys(const AvNode *n) { return n->keys.items; }
int av_node_child_count(const AvNode *n) { return n->children.len; }

AvNode *av_node_child_at(const AvNode *n, int i) {
  check_index(i, n->children.len, "child");
  return n->children.items[i];
}

int av_node_value_(AvNode *n, int line) {
  emit(n->pool->t, line, "nodes.read", "id", av_str(n->pool->id), "node", av_int(n->id), END);
  return n->value;
}

void av_node_set_value_(AvNode *n, int value, int line) {
  n->value = value;
  emit(n->pool->t, line, "nodes.value", "id", av_str(n->pool->id), "node", av_int(n->id), "value", av_int(value), END);
}

void av_node_set_child_(AvNode *n, const char *field, AvNode *to, int line) {
  bool found = false;
  for (int k = 0; k < n->links.len; k++) {
    if (strcmp(n->links.items[k].field, field) == 0) {
      n->links.items[k].to = to;
      found = true;
    }
  }
  if (!found) av_push(&n->links, (Link){av_strdup(field), to});
  emit(n->pool->t, line, "nodes.link", "id", av_str(n->pool->id), "node", av_int(n->id), "field", av_str(field), "to",
       node_id(to), END);
}

void av_node_mark_(AvNode *n, const char *state, int line) {
  emit(n->pool->t, line, "nodes.mark", "id", av_str(n->pool->id), "node", av_int(n->id), "state", av_str(state), END);
}

void av_node_note_(AvNode *n, const char *text, int line) {
  emit(n->pool->t, line, "nodes.note", "id", av_str(n->pool->id), "node", av_int(n->id), "text", av_str(text), END);
}

int av_node_key_(AvNode *n, int i, int line) {
  check_index(i, n->keys.len, "key");
  emit(n->pool->t, line, "nodes.read", "id", av_str(n->pool->id), "node", av_int(n->id), "i", av_int(i), END);
  return n->keys.items[i];
}

void av_node_set_keys_(AvNode *n, const int *keys, int count, int line) {
  AvInts copy = {0};
  for (int k = 0; k < count; k++) av_push(&copy, keys[k]);
  n->keys = copy;
  emit(n->pool->t, line, "nodes.keys", "id", av_str(n->pool->id), "node", av_int(n->id), "keys",
       av_int_list(copy.items, copy.len), END);
}

void av_node_set_children_(AvNode *n, AvNode *const *children, int count, int line) {
  n->children.len = 0;
  int *ids = AV_NEW(int, count + 1);
  for (int k = 0; k < count; k++) {
    av_push(&n->children, children[k]);
    ids[k] = children[k]->id;
  }
  emit(n->pool->t, line, "nodes.children", "id", av_str(n->pool->id), "node", av_int(n->id), "children",
       av_int_list(ids, count), END);
}

void av_node_colour_(AvNode *n, const char *colour, int line) {
  emit(n->pool->t, line, "nodes.colour", "id", av_str(n->pool->id), "node", av_int(n->id), "colour", av_str(colour),
       END);
}

// -- buckets ------------------------------------------------------------------------------

typedef struct {
  int key;
  int value;
} Entry;

typedef AV_VEC(Entry) Bucket;

struct AvBuckets {
  AvTracer *t;
  const char *id;
  AV_VEC(Bucket) b;
};

static Bucket *bucket_at(const AvBuckets *b, int bucket) {
  check_index(bucket, b->b.len, "bucket");
  return &b->b.items[bucket];
}

static Entry *entry_at(const AvBuckets *b, int bucket, int i) {
  Bucket *entries = bucket_at(b, bucket);
  check_index(i, entries->len, "bucket entry");
  return &entries->items[i];
}

static void empty_buckets(AvBuckets *b, int count) {
  b->b.len = 0;
  for (int k = 0; k < count; k++) av_push(&b->b, (Bucket){0});
}

AvBuckets *av_buckets_(AvTracer *t, const char *id, int count, const char *const *labels, int line) {
  AvBuckets *b = av_alloc(sizeof(AvBuckets));
  b->t = t;
  b->id = claim(t, id, "buckets");
  empty_buckets(b, count);
  if (labels == NULL) {
    emit(t, line, "buckets.new", "id", av_str(id), "count", av_int(count), END);
  } else {
    emit(t, line, "buckets.new", "id", av_str(id), "count", av_int(count), "labels", av_str_list(labels, count), END);
  }
  return b;
}

int av_buckets_count(const AvBuckets *b) { return b->b.len; }
int av_buckets_size(const AvBuckets *b, int bucket) { return bucket_at(b, bucket)->len; }
int av_buckets_peek_key(const AvBuckets *b, int bucket, int i) { return entry_at(b, bucket, i)->key; }
int av_buckets_value(const AvBuckets *b, int bucket, int i) { return entry_at(b, bucket, i)->value; }

void av_buckets_probe_(AvBuckets *b, int bucket, int line) {
  emit(b->t, line, "buckets.probe", "id", av_str(b->id), "bucket", av_int(bucket), END);
}

int av_buckets_key_(AvBuckets *b, int bucket, int i, int line) {
  int key = entry_at(b, bucket, i)->key;
  emit(b->t, line, "buckets.read", "id", av_str(b->id), "bucket", av_int(bucket), "i", av_int(i), END);
  return key;
}

void av_buckets_put_(AvBuckets *b, int bucket, int key, bool has_value, int value, const char *label, int line) {
  av_push(bucket_at(b, bucket), (Entry){key, value});
  emit(b->t, line, "buckets.put", "id", av_str(b->id), "bucket", av_int(bucket), "key", av_int(key), "value",
       has_value ? av_int(value) : av_null(), "label", av_str(label), END);
}

void av_buckets_set_value_(AvBuckets *b, int bucket, int i, int value, int line) {
  entry_at(b, bucket, i)->value = value;
  emit(b->t, line, "buckets.value", "id", av_str(b->id), "bucket", av_int(bucket), "i", av_int(i), "value",
       av_int(value), END);
}

void av_buckets_remove_(AvBuckets *b, int bucket, int i, int line) {
  entry_at(b, bucket, i);
  av_remove(bucket_at(b, bucket), i);
  emit(b->t, line, "buckets.remove", "id", av_str(b->id), "bucket", av_int(bucket), "i", av_int(i), END);
}

void av_buckets_mark_(AvBuckets *b, int bucket, const char *state, int line) {
  emit(b->t, line, "buckets.mark", "id", av_str(b->id), "bucket", av_int(bucket), "state", av_str(state), END);
}

void av_buckets_resize_(AvBuckets *b, int count, int line) {
  empty_buckets(b, count);
  emit(b->t, line, "buckets.resize", "id", av_str(b->id), "count", av_int(count), END);
}

// -- plane --------------------------------------------------------------------------------

struct AvPlane {
  AvTracer *t;
  const char *id;
  double x_min;
  double x_max;
  double y_min;
  double y_max;
  AvReals x;
  AvReals y;
};

AvPlane *av_plane_(AvTracer *t, const char *id, const AvJson *spec, int line) {
  AvPlane *p = av_alloc(sizeof(AvPlane));
  p->t = t;
  p->id = claim(t, id, "plane");
  p->x_min = av_get_real(spec, "x_min");
  p->x_max = av_get_real(spec, "x_max");
  p->y_min = av_get_real(spec, "y_min");
  p->y_max = av_get_real(spec, "y_max");
  emit(t, line, "plane.new", "id", av_str(id), "x_min", av_real(p->x_min), "x_max", av_real(p->x_max), "y_min",
       av_real(p->y_min), "y_max", av_real(p->y_max), "x_label", av_json(av_get(spec, "x_label")), "y_label",
       av_json(av_get(spec, "y_label")), END);
  return p;
}

double av_plane_x_min(const AvPlane *p) { return p->x_min; }
double av_plane_x_max(const AvPlane *p) { return p->x_max; }
double av_plane_y_min(const AvPlane *p) { return p->y_min; }
double av_plane_y_max(const AvPlane *p) { return p->y_max; }

double av_plane_x(const AvPlane *p, int point) {
  check_index(point, p->x.len, "point");
  return p->x.items[point];
}

double av_plane_y(const AvPlane *p, int point) {
  check_index(point, p->y.len, "point");
  return p->y.items[point];
}

void av_plane_field_(AvPlane *p, int cols, int rows, AvField f, void *context, bool relief, bool scaled, double lo,
                     double hi, int line) {
  double *values = AV_NEW(double, cols * rows + 1);
  int n = 0;
  for (int r = 0; r < rows; r++) {
    const double y = p->y_min + (p->y_max - p->y_min) * r / (rows - 1);
    for (int c = 0; c < cols; c++) {
      const double x = p->x_min + (p->x_max - p->x_min) * c / (cols - 1);
      values[n++] = f(context, x, y);
    }
  }
  if (scaled) {
    emit(p->t, line, "plane.field", "id", av_str(p->id), "cols", av_int(cols), "rows", av_int(rows), "values",
         av_real_list(values, n), "relief", av_bool(relief), "lo", av_real(lo), "hi", av_real(hi), END);
  } else {
    emit(p->t, line, "plane.field", "id", av_str(p->id), "cols", av_int(cols), "rows", av_int(rows), "values",
         av_real_list(values, n), "relief", av_bool(relief), END);
  }
}

int av_plane_add_(AvPlane *p, double x, double y, const char *label, const char *shape, int line) {
  av_push(&p->x, x);
  av_push(&p->y, y);
  int point = p->x.len - 1;
  emit(p->t, line, "plane.add", "id", av_str(p->id), "point", av_int(point), "x", av_real(x), "y", av_real(y), "label",
       av_str(label), "shape", av_str(shape), END);
  return point;
}

void av_plane_move_(AvPlane *p, int point, double x, double y, int line) {
  check_index(point, p->x.len, "point");
  p->x.items[point] = x;
  p->y.items[point] = y;
  emit(p->t, line, "plane.move", "id", av_str(p->id), "point", av_int(point), "x", av_real(x), "y", av_real(y), END);
}

void av_plane_remove_all_(AvPlane *p, const int *points, int n, int line) {
  emit(p->t, line, "plane.remove", "id", av_str(p->id), "points", av_int_list(points, n), END);
}

void av_plane_mark_all_(AvPlane *p, const int *points, int n, const char *state, int line) {
  emit(p->t, line, "plane.mark", "id", av_str(p->id), "points", av_int_list(points, n), "state", av_str(state), END);
}

void av_plane_group_(AvPlane *p, int point, bool has_group, int group, int line) {
  emit(p->t, line, "plane.group", "id", av_str(p->id), "point", av_int(point), "group",
       has_group ? av_int(group) : av_null(), END);
}

void av_plane_probe_(AvPlane *p, int point, int line) {
  emit(p->t, line, "plane.probe", "id", av_str(p->id), "point", av_int(point), END);
}

void av_plane_pair_(AvPlane *p, int a, int b, int line) {
  emit(p->t, line, "plane.pair", "id", av_str(p->id), "a", av_int(a), "b", av_int(b), END);
}

void av_plane_path_(AvPlane *p, const char *name, const double *xy, int n, bool closed, const char *state, bool fill,
                    int line) {
  if (!recording(p->t)) return;
  AvJson *points = av_json_array();
  for (int k = 0; k < n; k++) av_json_push(points, av_real_list(xy + 2 * k, 2));
  if (fill) {
    emit(p->t, line, "plane.path", "id", av_str(p->id), "name", av_str(name), "points", av_json(points), "closed",
         av_bool(true), "state", av_str(state), "fill", av_bool(true), END);
  } else {
    emit(p->t, line, "plane.path", "id", av_str(p->id), "name", av_str(name), "points", av_json(points), "closed",
         av_bool(closed), "state", av_str(state), END);
  }
}

void av_plane_extend_(AvPlane *p, const char *name, double x, double y, int line) {
  emit(p->t, line, "plane.extend", "id", av_str(p->id), "name", av_str(name), "x", av_real(x), "y", av_real(y), END);
}

// -- plot ---------------------------------------------------------------------------------

struct AvPlot {
  AvTracer *t;
  const char *id;
};

static bool listed(const char *const *names, int n, const char *name) {
  for (int k = 0; k < n; k++) {
    if (strcmp(names[k], name) == 0) return true;
  }
  return false;
}

AvPlot *av_plot_(AvTracer *t, const char *id, const char *const *series, int n, const char *x_label,
                 const char *y_label, AvPlotOptions options, int line) {
  AvPlot *c = av_alloc(sizeof(AvPlot));
  c->t = t;
  c->id = claim(t, id, "plot");
  for (int k = 0; k < options.step_count; k++) {
    if (!listed(series, n, options.steps[k])) av_fail("no series named '%s'", options.steps[k]);
  }
  bool ranged = options.y_min != 0.0 || options.y_max != 0.0;
  if (ranged && !(options.y_min < options.y_max)) av_fail("a fixed vertical range needs y_min < y_max");
  if (!recording(t)) return c;
  // Write the event by hand: its optional fields are decided here.
  FILE *out = t->out;
  fputs("{\"op\":\"plot.new\",\"id\":", out);
  av_write_string(out, id);
  fputs(",\"series\":", out);
  av_write_value(out, av_str_list(series, n));
  fputs(",\"x_label\":", out);
  av_write_value(out, av_str(x_label));
  fputs(",\"y_label\":", out);
  av_write_value(out, av_str(y_label));
  if (options.log_y) fputs(",\"y_scale\":\"log\"", out);
  if (ranged) {
    fputs(",\"y_min\":", out);
    av_write_value(out, av_real(options.y_min));
    fputs(",\"y_max\":", out);
    av_write_value(out, av_real(options.y_max));
  }
  if (options.step_count > 0) {
    fputs(",\"styles\":[", out);
    for (int k = 0; k < n; k++) {
      if (k > 0) putc(',', out);
      fputs(listed(options.steps, options.step_count, series[k]) ? "\"step\"" : "\"line\"", out);
    }
    putc(']', out);
  }
  fprintf(out, ",\"line\":%d}\n", line);
  return c;
}

void av_plot_add_(AvPlot *c, const char *series, double x, double y, int line) {
  emit(c->t, line, "plot.add", "id", av_str(c->id), "series", av_str(series), "x", av_real(x), "y", av_real(y), END);
}

void av_plot_reference_(AvPlot *c, const char *name, bool has_y, double y, int line) {
  emit(c->t, line, "plot.reference", "id", av_str(c->id), "name", av_str(name), "y", has_y ? av_real(y) : av_null(),
       END);
}

// -- network ------------------------------------------------------------------------------

struct AvNet {
  AvTracer *t;
  const char *id;
};

AvNet *av_net_(AvTracer *t, const char *id, const int *layers, int nlayers, const char *const *inputs, int ninputs,
               const char *const *outputs, int noutputs, int line) {
  AvNet *n = av_alloc(sizeof(AvNet));
  n->t = t;
  n->id = claim(t, id, "net");
  emit(t, line, "net.new", "id", av_str(id), "layers", av_int_list(layers, nlayers), "inputs",
       inputs ? av_str_list(inputs, ninputs) : av_null(), "outputs", outputs ? av_str_list(outputs, noutputs) : av_null(),
       END);
  return n;
}

void av_net_set_weights_(AvNet *n, int layer, const double *weights, int rows, int cols, const double *biases, int line) {
  if (!recording(n->t)) return;
  AvJson *matrix = av_json_array();
  for (int j = 0; j < rows; j++) av_json_push(matrix, av_real_list(weights + j * cols, cols));
  emit(n->t, line, "net.weights", "id", av_str(n->id), "layer", av_int(layer), "weights", av_json(matrix), "biases",
       av_real_list(biases, rows), END);
}

void av_net_activate_(AvNet *n, int layer, const double *values, int count, int line) {
  emit(n->t, line, "net.activate", "id", av_str(n->id), "layer", av_int(layer), "values", av_real_list(values, count),
       END);
}

void av_net_error_(AvNet *n, int layer, const double *values, int count, int line) {
  emit(n->t, line, "net.error", "id", av_str(n->id), "layer", av_int(layer), "values", av_real_list(values, count), END);
}

void av_net_clear_(AvNet *n, int line) { emit(n->t, line, "net.clear", "id", av_str(n->id), END); }

// -- text ---------------------------------------------------------------------------------

struct AvText {
  AvTracer *t;
  const char *id;
  char *s;
  int len;
  int cap;
};

static void text_reserve(AvText *s, int need) {
  if (need + 1 <= s->cap) return;
  int cap = s->cap < 16 ? 16 : s->cap;
  while (cap < need + 1) cap *= 2;
  char *grown = av_alloc((size_t)cap);
  memcpy(grown, s->s, (size_t)s->len + 1);
  s->s = grown;
  s->cap = cap;
}

AvText *av_text_(AvTracer *t, const char *id, const char *text, int line) {
  AvText *s = av_alloc(sizeof(AvText));
  s->t = t;
  s->id = claim(t, id, "text");
  s->len = (int)strlen(text);
  s->cap = s->len + 1;
  s->s = av_strdup(text);
  emit(t, line, "text.new", "id", av_str(id), "text", av_str(text), END);
  return s;
}

int av_text_size(const AvText *s) { return s->len; }

char av_text_peek(const AvText *s, int i) {
  check_index(i, s->len, "text position");
  return s->s[i];
}

const char *av_text_str(const AvText *s) { return s->s; }

char av_text_get_(AvText *s, int i, int line) {
  check_index(i, s->len, "text position");
  emit(s->t, line, "text.get", "id", av_str(s->id), "i", av_int(i), END);
  return s->s[i];
}

bool av_text_equal_(AvText *s, int i, const AvText *other, int j, int line) {
  check_index(i, s->len, "text position");
  check_index(j, other->len, "text position");
  emit(s->t, line, "text.compare", "id", av_str(s->id), "i", av_int(i), "other", av_str(other->id), "j", av_int(j), END);
  return s->s[i] == other->s[j];
}

void av_text_align_(AvText *s, const AvText *under, int offset, int line) {
  emit(s->t, line, "text.align", "id", av_str(s->id), "under", av_str(under->id), "offset", av_int(offset), END);
}

void av_text_append_(AvText *s, const char *text, int line) {
  int n = (int)strlen(text);
  text_reserve(s, s->len + n);
  memcpy(s->s + s->len, text, (size_t)n + 1);
  s->len += n;
  emit(s->t, line, "text.append", "id", av_str(s->id), "text", av_str(text), END);
}

void av_text_splice_(AvText *s, int i, int count, const char *text, int line) {
  if (i < 0 || i > s->len) av_fail("text position %d is out of range (length %d)", i, s->len);
  if (count < 0) av_fail("cannot remove %d characters", count);
  int removed = count < s->len - i ? count : s->len - i;
  int n = (int)strlen(text);
  text_reserve(s, s->len - removed + n);
  memmove(s->s + i + n, s->s + i + removed, (size_t)(s->len - i - removed) + 1);
  memcpy(s->s + i, text, (size_t)n);
  s->len += n - removed;
  emit(s->t, line, "text.splice", "id", av_str(s->id), "i", av_int(i), "count", av_int(count), "text", av_str(text),
       END);
}

void av_text_mark_(AvText *s, int i, const char *state, int line) {
  emit(s->t, line, "text.mark", "id", av_str(s->id), "i", av_int(i), "state", av_str(state), END);
}

void av_text_range_(AvText *s, const char *name, int lo, int hi, int line) {
  emit(s->t, line, "text.range", "id", av_str(s->id), "name", av_str(name), "lo", av_int(lo), "hi", av_int(hi), END);
}

void av_text_pointer_(AvText *s, const char *name, int i, int line) {
  emit(s->t, line, "text.pointer", "id", av_str(s->id), "name", av_str(name), "i", av_int(i), END);
}

// -- pegs ---------------------------------------------------------------------------------

struct AvPegs {
  AvTracer *t;
  const char *id;
  AV_VEC(AvInts) pegs;
};

AvPegs *av_pegs_(AvTracer *t, const char *id, const char *const *names, int n, int discs, int line) {
  AvPegs *p = av_alloc(sizeof(AvPegs));
  p->t = t;
  p->id = claim(t, id, "pegs");
  for (int k = 0; k < n; k++) av_push(&p->pegs, (AvInts){0});
  for (int disc = discs; disc >= 1; disc--) av_push(&p->pegs.items[0], disc);
  emit(t, line, "pegs.new", "id", av_str(id), "pegs", av_str_list(names, n), "discs", av_int(discs), END);
  return p;
}

int av_pegs_count(const AvPegs *p) { return p->pegs.len; }

int av_pegs_height(const AvPegs *p, int peg) {
  check_index(peg, p->pegs.len, "peg");
  return p->pegs.items[peg].len;
}

int av_pegs_top(const AvPegs *p, int peg) {
  return av_pegs_height(p, peg) == 0 ? 0 : av_last(&p->pegs.items[peg]);
}

void av_pegs_move_(AvPegs *p, int from, int to, int line) {
  if (av_pegs_height(p, from) == 0) av_fail("there is no disc to move");
  int disc = av_pegs_top(p, from);
  if (av_pegs_height(p, to) > 0 && av_pegs_top(p, to) < disc) av_fail("a disc may not go on a smaller one");
  p->pegs.items[from].len--;
  av_push(&p->pegs.items[to], disc);
  emit(p->t, line, "pegs.move", "id", av_str(p->id), "from", av_int(from), "to", av_int(to), END);
}

// -- sequences ----------------------------------------------------------------------------

static const char *new_seq(AvTracer *t, const char *id, const char *kind, const char *of, int line) {
  const char *copy = claim(t, id, "seq");
  emit(t, line, "seq.new", "id", av_str(id), "kind", av_str(kind), "of", av_str(of), END);
  return copy;
}

static void check_not_empty(int size, const char *what) {
  if (size == 0) av_fail("the %s is empty", what);
}

struct AvQueue {
  AvTracer *t;
  const char *id;
  AvInts items;
  int head;
};

AvQueue *av_queue_(AvTracer *t, const char *id, const char *of, int line) {
  AvQueue *q = av_alloc(sizeof(AvQueue));
  q->t = t;
  q->id = new_seq(t, id, "queue", of, line);
  return q;
}

int av_queue_size(const AvQueue *q) { return q->items.len - q->head; }
bool av_queue_empty(const AvQueue *q) { return av_queue_size(q) == 0; }

int av_queue_front(const AvQueue *q) {
  check_not_empty(av_queue_size(q), "queue");
  return q->items.items[q->head];
}

void av_queue_push_(AvQueue *q, int value, int line) {
  av_push(&q->items, value);
  emit(q->t, line, "seq.push_back", "id", av_str(q->id), "value", av_int(value), END);
}

int av_queue_pop_(AvQueue *q, int line) {
  int value = av_queue_front(q);
  q->head++;
  emit(q->t, line, "seq.pop_front", "id", av_str(q->id), END);
  return value;
}

struct AvStack {
  AvTracer *t;
  const char *id;
  AvInts items;
};

AvStack *av_stack_(AvTracer *t, const char *id, const char *of, int line) {
  AvStack *s = av_alloc(sizeof(AvStack));
  s->t = t;
  s->id = new_seq(t, id, "stack", of, line);
  return s;
}

int av_stack_size(const AvStack *s) { return s->items.len; }
bool av_stack_empty(const AvStack *s) { return s->items.len == 0; }

int av_stack_top(const AvStack *s) {
  check_not_empty(s->items.len, "stack");
  return av_last(&s->items);
}

void av_stack_push_(AvStack *s, int value, int line) {
  av_push(&s->items, value);
  emit(s->t, line, "seq.push_back", "id", av_str(s->id), "value", av_int(value), END);
}

int av_stack_pop_(AvStack *s, int line) {
  check_not_empty(s->items.len, "stack");
  int value = av_pop(&s->items);
  emit(s->t, line, "seq.pop_back", "id", av_str(s->id), END);
  return value;
}

struct AvList {
  AvTracer *t;
  const char *id;
  AvInts items;
};

AvList *av_list_(AvTracer *t, const char *id, const char *of, int line) {
  AvList *l = av_alloc(sizeof(AvList));
  l->t = t;
  l->id = new_seq(t, id, "list", of, line);
  return l;
}

int av_list_size(const AvList *l) { return l->items.len; }
bool av_list_empty(const AvList *l) { return l->items.len == 0; }

int av_list_get(const AvList *l, int i) {
  check_index(i, l->items.len, "list index");
  return l->items.items[i];
}

const int *av_list_values(const AvList *l) { return l->items.items; }

void av_list_append_(AvList *l, int value, int line) {
  av_push(&l->items, value);
  emit(l->t, line, "seq.push_back", "id", av_str(l->id), "value", av_int(value), END);
}

typedef struct {
  double priority;
  int value;
} Ranked;

struct AvPriorityQueue {
  AvTracer *t;
  const char *id;
  AV_VEC(Ranked) items;  // sorted by (priority, value), stable
};

AvPriorityQueue *av_priority_queue_(AvTracer *t, const char *id, const char *of, int line) {
  AvPriorityQueue *q = av_alloc(sizeof(AvPriorityQueue));
  q->t = t;
  q->id = new_seq(t, id, "priority", of, line);
  return q;
}

int av_priority_queue_size(const AvPriorityQueue *q) { return q->items.len; }
bool av_priority_queue_empty(const AvPriorityQueue *q) { return q->items.len == 0; }

double av_priority_queue_min_priority(const AvPriorityQueue *q) {
  check_not_empty(q->items.len, "priority queue");
  return q->items.items[0].priority;
}

void av_priority_queue_push_(AvPriorityQueue *q, int value, double priority, int line) {
  int i = 0;
  while (i < q->items.len && (q->items.items[i].priority < priority ||
                              (q->items.items[i].priority == priority && q->items.items[i].value <= value))) {
    i++;
  }
  av_insert(&q->items, i, (Ranked){priority, value});
  emit(q->t, line, "seq.insert", "id", av_str(q->id), "i", av_int(i), "value", av_int(value), "priority",
       av_real(priority), END);
}

int av_priority_queue_pop_(AvPriorityQueue *q, int line) {
  check_not_empty(q->items.len, "priority queue");
  int value = q->items.items[0].value;
  av_remove(&q->items, 0);
  emit(q->t, line, "seq.pop_front", "id", av_str(q->id), END);
  return value;
}

struct AvSymbolQueue {
  AvTracer *t;
  const char *id;
  AvStrs items;
  int head;
};

AvSymbolQueue *av_symbol_queue_(AvTracer *t, const char *id, int line) {
  AvSymbolQueue *q = av_alloc(sizeof(AvSymbolQueue));
  q->t = t;
  q->id = new_seq(t, id, "queue", NULL, line);
  return q;
}

int av_symbol_queue_size(const AvSymbolQueue *q) { return q->items.len - q->head; }
bool av_symbol_queue_empty(const AvSymbolQueue *q) { return av_symbol_queue_size(q) == 0; }

const char *av_symbol_queue_front(const AvSymbolQueue *q) {
  check_not_empty(av_symbol_queue_size(q), "queue");
  return q->items.items[q->head];
}

void av_symbol_queue_push_(AvSymbolQueue *q, const char *value, int line) {
  av_push(&q->items, av_strdup(value));
  emit(q->t, line, "seq.push_back", "id", av_str(q->id), "value", av_str(value), END);
}

const char *av_symbol_queue_pop_(AvSymbolQueue *q, int line) {
  const char *value = av_symbol_queue_front(q);
  q->head++;
  emit(q->t, line, "seq.pop_front", "id", av_str(q->id), END);
  return value;
}

struct AvSymbolStack {
  AvTracer *t;
  const char *id;
  AvStrs items;
};

AvSymbolStack *av_symbol_stack_(AvTracer *t, const char *id, int line) {
  AvSymbolStack *s = av_alloc(sizeof(AvSymbolStack));
  s->t = t;
  s->id = new_seq(t, id, "stack", NULL, line);
  return s;
}

int av_symbol_stack_size(const AvSymbolStack *s) { return s->items.len; }
bool av_symbol_stack_empty(const AvSymbolStack *s) { return s->items.len == 0; }

const char *av_symbol_stack_top(const AvSymbolStack *s) {
  check_not_empty(s->items.len, "stack");
  return av_last(&s->items);
}

void av_symbol_stack_push_(AvSymbolStack *s, const char *value, int line) {
  av_push(&s->items, av_strdup(value));
  emit(s->t, line, "seq.push_back", "id", av_str(s->id), "value", av_str(value), END);
}

const char *av_symbol_stack_pop_(AvSymbolStack *s, int line) {
  check_not_empty(s->items.len, "stack");
  const char *value = av_pop(&s->items);
  emit(s->t, line, "seq.pop_back", "id", av_str(s->id), END);
  return value;
}

struct AvSymbolList {
  AvTracer *t;
  const char *id;
  AvStrs items;
};

AvSymbolList *av_symbol_list_(AvTracer *t, const char *id, int line) {
  AvSymbolList *l = av_alloc(sizeof(AvSymbolList));
  l->t = t;
  l->id = new_seq(t, id, "list", NULL, line);
  return l;
}

int av_symbol_list_size(const AvSymbolList *l) { return l->items.len; }
bool av_symbol_list_empty(const AvSymbolList *l) { return l->items.len == 0; }

const char *av_symbol_list_get(const AvSymbolList *l, int i) {
  check_index(i, l->items.len, "list index");
  return l->items.items[i];
}

const char *const *av_symbol_list_values(const AvSymbolList *l) { return l->items.items; }

void av_symbol_list_append_(AvSymbolList *l, const char *value, int line) {
  av_push(&l->items, av_strdup(value));
  emit(l->t, line, "seq.push_back", "id", av_str(l->id), "value", av_str(value), END);
}

typedef struct {
  double priority;
  const char *value;
} RankedSymbol;

struct AvSymbolPriorityQueue {
  AvTracer *t;
  const char *id;
  AV_VEC(RankedSymbol) items;  // sorted by (priority, value), stable
};

AvSymbolPriorityQueue *av_symbol_priority_queue_(AvTracer *t, const char *id, int line) {
  AvSymbolPriorityQueue *q = av_alloc(sizeof(AvSymbolPriorityQueue));
  q->t = t;
  q->id = new_seq(t, id, "priority", NULL, line);
  return q;
}

int av_symbol_priority_queue_size(const AvSymbolPriorityQueue *q) { return q->items.len; }
bool av_symbol_priority_queue_empty(const AvSymbolPriorityQueue *q) { return q->items.len == 0; }

double av_symbol_priority_queue_min_priority(const AvSymbolPriorityQueue *q) {
  check_not_empty(q->items.len, "priority queue");
  return q->items.items[0].priority;
}

void av_symbol_priority_queue_push_(AvSymbolPriorityQueue *q, const char *value, double priority, int line) {
  int i = 0;
  while (i < q->items.len && (q->items.items[i].priority < priority ||
                              (q->items.items[i].priority == priority && strcmp(q->items.items[i].value, value) <= 0))) {
    i++;
  }
  av_insert(&q->items, i, (RankedSymbol){priority, av_strdup(value)});
  emit(q->t, line, "seq.insert", "id", av_str(q->id), "i", av_int(i), "value", av_str(value), "priority",
       av_real(priority), END);
}

const char *av_symbol_priority_queue_pop_(AvSymbolPriorityQueue *q, int line) {
  check_not_empty(q->items.len, "priority queue");
  const char *value = q->items.items[0].value;
  av_remove(&q->items, 0);
  emit(q->t, line, "seq.pop_front", "id", av_str(q->id), END);
  return value;
}
