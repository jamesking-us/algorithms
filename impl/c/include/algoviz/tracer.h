// The C tracer library.
//
// A tracer writes trace events (spec/trace-v1.md) to a file. Algorithms never build events by
// hand: they use traced structures made by av_array, av_graph, av_queue and the rest, which hold
// their data like ordinary containers and record what is done to them.
//
// Every call that records an event is a macro that passes the caller's __LINE__ on to a function
// of the same name with a trailing underscore: av_array_get(a, i) is av_array_get_(a, i, __LINE__).
// Call the underscore form directly only to pass on a line of your own. Calls that record nothing
// (sizes, peeks) are plain functions.
//
// Optional strings are NULL when absent (a queue's `of`, a chart's axis labels, a node's label), and
// lists are a pointer and a count. All structures live until the end of the run.
#ifndef ALGOVIZ_TRACER_H
#define ALGOVIZ_TRACER_H

#include <stdbool.h>
#include <stdio.h>

#include "algoviz/json.h"

typedef struct AvTracer AvTracer;

// -- the tracer ---------------------------------------------------------------------------

// A tracer that writes to `out`, or records nothing if `out` is NULL (for tests).
AvTracer *av_tracer_new(FILE *out);
AvTracer *av_tracer_none(void);
bool av_enabled(const AvTracer *t);
void av_header(AvTracer *t, const char *topic, const char *input);

// Stop recording until av_resume. The algorithm runs on; its steps are just not shown.
void av_pause(AvTracer *t);
void av_resume(AvTracer *t);

// A caption.
#define av_note(t, text) av_note_((t), (text), __LINE__)
void av_note_(AvTracer *t, const char *text, int line);
// A caption made as printf makes it: av_notef(t, "%d balls in %d bins", balls, bins).
#define av_notef(t, ...) av_notef_((t), __LINE__, __VA_ARGS__)
void av_notef_(AvTracer *t, int line, const char *format, ...) __attribute__((format(printf, 3, 4)));

// Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive".
#define av_legend(t, state, name) av_legend_((t), (state), (name), __LINE__)
void av_legend_(AvTracer *t, const char *state, const char *name, int line);

// Show a named variable: av_set(t, "distance", av_int(d)). av_null() removes it.
#define av_set(t, name, value) av_set_((t), (name), (value), __LINE__)
void av_set_(AvTracer *t, const char *name, AvValue value, int line);

// One argument of a call shown on the call stack: {"lo", av_int(lo)}.
typedef struct {
  const char *name;
  AvValue value;
} AvArg;

// Push a frame on the displayed call stack: av_enter(t, "solve") with no arguments, or
// av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)}).
#define av_enter(t, name) av_enter_((t), (name), NULL, 0, __LINE__)
#define av_enter_with(t, name, ...) \
  av_enter_((t), (name), (AvArg[]){__VA_ARGS__}, (int)(sizeof((AvArg[]){__VA_ARGS__}) / sizeof(AvArg)), __LINE__)
void av_enter_(AvTracer *t, const char *name, const AvArg *args, int count, int line);
// Pop the top frame of the displayed call stack.
#define av_exit(t) av_exit_((t), __LINE__)
void av_exit_(AvTracer *t, int line);

// -- array --------------------------------------------------------------------------------

typedef struct AvArray AvArray;

// An array of integers, drawn as a row of bars. The values are copied.
#define av_array(t, id, values, n) av_array_((t), (id), (values), (n), NULL, NULL, __LINE__)
// The same, from a JSON array of integers such as av_get(input, "values").
#define av_array_json(t, id, json) av_array_json_((t), (id), (json), __LINE__)
// Also drawn as the binary tree a heap stores in it: element i over elements 2i+1 and 2i+2.
#define av_heap_array(t, id, values, n) av_array_((t), (id), (values), (n), "heap", NULL, __LINE__)
// Each element carries a short name, drawn under its bar in place of the index.
#define av_labelled_array(t, id, values, n, labels) av_array_((t), (id), (values), (n), NULL, (labels), __LINE__)
AvArray *av_array_(AvTracer *t, const char *id, const int *values, int n, const char *layout,
                   const char *const *labels, int line);
AvArray *av_array_json_(AvTracer *t, const char *id, const AvJson *values, int line);

int av_array_size(const AvArray *a);
// Element i, untraced.
int av_array_peek(const AvArray *a, int i);
// The current contents, untraced.
const int *av_array_values(const AvArray *a);

#define av_array_get(a, i) av_array_get_((a), (i), __LINE__)
#define av_array_set(a, i, value) av_array_set_((a), (i), (value), __LINE__)
// Is a[i] < a[j]?
#define av_array_less(a, i, j) av_array_less_((a), (i), (j), __LINE__)
#define av_array_swap(a, i, j) av_array_swap_((a), (i), (j), __LINE__)
#define av_array_mark(a, i, state) av_array_mark_((a), (i), (state), __LINE__)
// Highlight the inclusive range lo..hi. lo > hi removes it.
#define av_array_range(a, name, lo, hi) av_array_range_((a), (name), (lo), (hi), __LINE__)
// Show a named index pointer. -1 removes it.
#define av_array_pointer(a, name, i) av_array_pointer_((a), (name), (i), __LINE__)
// Slots from `size` on are drawn empty, slots from `capacity` on not at all.
#define av_array_extent(a, size, capacity) av_array_extent_((a), (size), (capacity), __LINE__)
int av_array_get_(AvArray *a, int i, int line);
void av_array_set_(AvArray *a, int i, int value, int line);
bool av_array_less_(AvArray *a, int i, int j, int line);
void av_array_swap_(AvArray *a, int i, int j, int line);
void av_array_mark_(AvArray *a, int i, const char *state, int line);
void av_array_range_(AvArray *a, const char *name, int lo, int hi, int line);
void av_array_pointer_(AvArray *a, const char *name, int i, int line);
void av_array_extent_(AvArray *a, int size, int capacity, int line);

// -- graph --------------------------------------------------------------------------------

typedef struct AvGraph AvGraph;
typedef struct {
  int u;
  int v;
  double weight;
} AvEdge;

// A graph from the standard input shape. `layout` is NULL, or "layers", "layers-down",
// "layers-left" or "layers-up" to draw a directed graph in layers.
#define av_graph(t, id, spec, layout) av_graph_((t), (id), (spec), (layout), __LINE__)
// A graph with no nodes yet, to be grown with av_graph_add_node and av_graph_add_edge.
#define av_empty_graph(t, id, directed, layout) av_empty_graph_((t), (id), (directed), (layout), __LINE__)
AvGraph *av_graph_(AvTracer *t, const char *id, const AvJson *spec, const char *layout, int line);
AvGraph *av_empty_graph_(AvTracer *t, const char *id, bool directed, const char *layout, int line);

int av_graph_size(const AvGraph *g);
bool av_graph_directed(const AvGraph *g);
const char *av_graph_label(const AvGraph *g, int node);
// The weight of edge u-v (1 if the input gives none).
double av_graph_weight(const AvGraph *g, int u, int v);
// All edges in input order, untraced.
int av_graph_edge_count(const AvGraph *g);
AvEdge av_graph_edge(const AvGraph *g, int k);
// The number of neighbours of u, and the k-th of them untraced.
int av_graph_degree(const AvGraph *g, int u);
int av_graph_peek_neighbor(const AvGraph *g, int u, int k);

// The k-th neighbour of u, in input order, recording the edge inspection. Visit them all with
//     for (int k = 0; k < av_graph_degree(g, u); k++) { int v = av_graph_neighbor(g, u, k); ... }
#define av_graph_neighbor(g, u, k) av_graph_neighbor_((g), (u), (k), __LINE__)
// Record that edge u-v is being examined, for algorithms that walk the edge list.
#define av_graph_inspect(g, u, v) av_graph_inspect_((g), (u), (v), __LINE__)
#define av_graph_mark_node(g, node, state) av_graph_mark_node_((g), (node), (state), __LINE__)
#define av_graph_mark_edge(g, u, v, state) av_graph_mark_edge_((g), (u), (v), (state), __LINE__)
// Show a number beside a node; av_graph_clear_value removes it.
#define av_graph_set_value(g, node, value) av_graph_set_value_((g), (node), (value), __LINE__)
#define av_graph_clear_value(g, node) av_graph_clear_value_((g), (node), __LINE__)
// Change the weight of edge u-v (both ways if undirected), as av_graph_weight and av_graph_edge see it.
#define av_graph_set_weight(g, u, v, weight) av_graph_set_weight_((g), (u), (v), (weight), __LINE__)
// Show text such as "3/5" on edge u-v in place of its weight. NULL clears it.
#define av_graph_label_edge(g, u, v, text) av_graph_label_edge_((g), (u), (v), (text), __LINE__)
// Add a node and return its number; the _xy form gives layout hints x and y in 0..1.
#define av_graph_add_node(g, label) av_graph_add_node_((g), (label), false, 0, 0, __LINE__)
#define av_graph_add_node_xy(g, label, x, y) av_graph_add_node_((g), (label), true, (x), (y), __LINE__)
// Add edge u-v with a weight (Python's default is 1). It comes after every existing edge.
#define av_graph_add_edge(g, u, v, weight) av_graph_add_edge_((g), (u), (v), (weight), __LINE__)
// Remove edge u-v (the first one, if there are several).
#define av_graph_remove_edge(g, u, v) av_graph_remove_edge_((g), (u), (v), __LINE__)
int av_graph_neighbor_(AvGraph *g, int u, int k, int line);
void av_graph_inspect_(AvGraph *g, int u, int v, int line);
void av_graph_mark_node_(AvGraph *g, int node, const char *state, int line);
void av_graph_mark_edge_(AvGraph *g, int u, int v, const char *state, int line);
void av_graph_set_value_(AvGraph *g, int node, double value, int line);
void av_graph_clear_value_(AvGraph *g, int node, int line);
void av_graph_set_weight_(AvGraph *g, int u, int v, double weight, int line);
void av_graph_label_edge_(AvGraph *g, int u, int v, const char *text, int line);
int av_graph_add_node_(AvGraph *g, const char *label, bool has_xy, double x, double y, int line);
void av_graph_add_edge_(AvGraph *g, int u, int v, double weight, int line);
void av_graph_remove_edge_(AvGraph *g, int u, int v, int line);

// -- grid and table -----------------------------------------------------------------------

typedef struct AvGrid AvGrid;

// A grid from the standard input shape: a map ({"cells": [...]}) or a table ({"values": [...]}).
#define av_grid(t, id, spec) av_grid_((t), (id), (spec), __LINE__)
// An empty table with one row and one column per label. A NULL list of row labels gives `nrows`
// rows without labels (and row_labels null); a table may start with no rows and grow by av_grid_add_row.
#define av_table(t, id, row_labels, nrows, col_labels, ncols) \
  av_table_((t), (id), (row_labels), (nrows), (col_labels), (ncols), __LINE__)
AvGrid *av_grid_(AvTracer *t, const char *id, const AvJson *spec, int line);
AvGrid *av_table_(AvTracer *t, const char *id, const char *const *row_labels, int nrows, const char *const *col_labels,
                  int ncols, int line);

int av_grid_rows(const AvGrid *g);
int av_grid_cols(const AvGrid *g);
int av_grid_size(const AvGrid *g);  // the number of cells
// The single number that names cell (r, c), and back again.
int av_grid_cell(const AvGrid *g, int r, int c);
int av_grid_row(const AvGrid *g, int cell);
int av_grid_col(const AvGrid *g, int cell);
bool av_grid_is_wall(const AvGrid *g, int r, int c);
// The cell's value, untraced (0 if never set).
int av_grid_value(const AvGrid *g, int r, int c);
double av_grid_real_value(const AvGrid *g, int r, int c);
// The number of open cells above, right of, below and left of `cell`.
int av_grid_neighbor_count(const AvGrid *g, int cell);

// The k-th open neighbour of `cell` (above, right, below, left), recording the inspection:
//     for (int k = 0; k < av_grid_neighbor_count(g, cell); k++) { int next = av_grid_neighbor(g, cell, k); ... }
#define av_grid_neighbor(g, cell, k) av_grid_neighbor_((g), (cell), (k), __LINE__)
#define av_grid_get(g, r, c) av_grid_get_((g), (r), (c), __LINE__)
#define av_grid_set(g, r, c, value) av_grid_set_((g), (r), (c), (value), __LINE__)
// Show the cell empty again. Its value reads as 0.
#define av_grid_clear(g, r, c) av_grid_clear_((g), (r), (c), __LINE__)
// Cells that hold real numbers: a cell shows two or three significant figures and the caption the full value.
#define av_grid_get_real(g, r, c) av_grid_get_real_((g), (r), (c), __LINE__)
#define av_grid_set_real(g, r, c, value) av_grid_set_real_((g), (r), (c), (value), __LINE__)
// Show a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0.
#define av_grid_set_text(g, r, c, text) av_grid_set_text_((g), (r), (c), (text), __LINE__)
#define av_grid_mark(g, r, c, state) av_grid_mark_((g), (r), (c), (state), __LINE__)
#define av_grid_set_cell(g, cell, value) av_grid_set_((g), av_grid_row((g), (cell)), av_grid_col((g), (cell)), (value), __LINE__)
#define av_grid_mark_cell(g, cell, state) av_grid_mark_((g), av_grid_row((g), (cell)), av_grid_col((g), (cell)), (state), __LINE__)
// Add an empty row at the bottom and return its index. `label` is its heading in a table made with
// row labels, and NULL in one without.
#define av_grid_add_row(g, label) av_grid_add_row_((g), (label), __LINE__)
int av_grid_neighbor_(AvGrid *g, int cell, int k, int line);
int av_grid_get_(AvGrid *g, int r, int c, int line);
void av_grid_set_(AvGrid *g, int r, int c, int value, int line);
void av_grid_clear_(AvGrid *g, int r, int c, int line);
double av_grid_get_real_(AvGrid *g, int r, int c, int line);
void av_grid_set_real_(AvGrid *g, int r, int c, double value, int line);
void av_grid_set_text_(AvGrid *g, int r, int c, const char *text, int line);
void av_grid_mark_(AvGrid *g, int r, int c, const char *state, int line);
int av_grid_add_row_(AvGrid *g, const char *label, int line);

// -- linked nodes -------------------------------------------------------------------------

typedef struct AvNodes AvNodes;
typedef struct AvNode AvNode;

// A pool of nodes drawn as a "list" (following next) or a "tree" (children below their parent).
#define av_nodes(t, id, layout) av_nodes_((t), (id), (layout), __LINE__)
AvNodes *av_nodes_(AvTracer *t, const char *id, const char *layout, int line);

// A new node holding a value; the _label form shows `label` instead of the value.
#define av_nodes_create(nodes, value) av_nodes_create_((nodes), (value), NULL, __LINE__)
#define av_nodes_create_label(nodes, value, label) av_nodes_create_((nodes), (value), (label), __LINE__)
// A node holding several keys in order, as a B-tree node does.
#define av_nodes_create_keys(nodes, keys, n) av_nodes_create_keys_((nodes), (keys), (n), __LINE__)
// Release a node: it disappears from the picture, with its links.
#define av_nodes_free(nodes, node) av_nodes_free_((nodes), (node), __LINE__)
// Show a named reference to a node, or to nothing if node is NULL; av_nodes_drop stops showing it.
#define av_nodes_pointer(nodes, name, node) av_nodes_pointer_((nodes), (name), (node), __LINE__)
#define av_nodes_drop(nodes, name) av_nodes_drop_((nodes), (name), __LINE__)
AvNode *av_nodes_create_(AvNodes *nodes, int value, const char *label, int line);
AvNode *av_nodes_create_keys_(AvNodes *nodes, const int *keys, int n, int line);
void av_nodes_free_(AvNodes *nodes, AvNode *node, int line);
void av_nodes_pointer_(AvNodes *nodes, const char *name, AvNode *node, int line);
void av_nodes_drop_(AvNodes *nodes, const char *name, int line);

// The node's number, in order of creation.
int av_node_id(const AvNode *n);
// The value, untraced.
int av_node_peek(const AvNode *n);
// The node a link points to, or NULL. Following a link records nothing.
AvNode *av_node_child(const AvNode *n, const char *field);
AvNode *av_node_next(const AvNode *n);
AvNode *av_node_prev(const AvNode *n);
AvNode *av_node_left(const AvNode *n);
AvNode *av_node_right(const AvNode *n);
AvNode *av_node_parent(const AvNode *n);
int av_node_key_count(const AvNode *n);
int av_node_peek_key(const AvNode *n, int i);
const int *av_node_keys(const AvNode *n);
int av_node_child_count(const AvNode *n);
AvNode *av_node_child_at(const AvNode *n, int i);

// Read the value (the node flashes).
#define av_node_value(n) av_node_value_((n), __LINE__)
#define av_node_set_value(n, value) av_node_set_value_((n), (value), __LINE__)
// Point link `field` at another node, or at nothing with NULL.
#define av_node_set_child(n, field, to) av_node_set_child_((n), (field), (to), __LINE__)
#define av_node_set_next(n, to) av_node_set_child_((n), "next", (to), __LINE__)
#define av_node_set_prev(n, to) av_node_set_child_((n), "prev", (to), __LINE__)
#define av_node_set_left(n, to) av_node_set_child_((n), "left", (to), __LINE__)
#define av_node_set_right(n, to) av_node_set_child_((n), "right", (to), __LINE__)
#define av_node_set_parent(n, to) av_node_set_child_((n), "parent", (to), __LINE__)
#define av_node_mark(n, state) av_node_mark_((n), (state), __LINE__)
// A few characters beside the node: a height, a bound, a count. "" removes them.
#define av_node_note(n, text) av_node_note_((n), (text), __LINE__)
// Read key i of a node of keys.
#define av_node_key(n, i) av_node_key_((n), (i), __LINE__)
#define av_node_set_keys(n, keys, count) av_node_set_keys_((n), (keys), (count), __LINE__)
// Replace the node's ordered children (links named 0, 1, 2, ...). A count of 0 makes it a leaf.
#define av_node_set_children(n, children, count) av_node_set_children_((n), (children), (count), __LINE__)
// Paint the node "red" or "black"; "" removes the paint.
#define av_node_colour(n, colour) av_node_colour_((n), (colour), __LINE__)
int av_node_value_(AvNode *n, int line);
void av_node_set_value_(AvNode *n, int value, int line);
void av_node_set_child_(AvNode *n, const char *field, AvNode *to, int line);
void av_node_mark_(AvNode *n, const char *state, int line);
void av_node_note_(AvNode *n, const char *text, int line);
int av_node_key_(AvNode *n, int i, int line);
void av_node_set_keys_(AvNode *n, const int *keys, int count, int line);
void av_node_set_children_(AvNode *n, AvNode *const *children, int count, int line);
void av_node_colour_(AvNode *n, const char *colour, int line);

// -- buckets ------------------------------------------------------------------------------

typedef struct AvBuckets AvBuckets;

// A hash table of `count` empty buckets, numbered, or headed by labels.
#define av_buckets(t, id, count) av_buckets_((t), (id), (count), NULL, __LINE__)
#define av_labelled_buckets(t, id, count, labels) av_buckets_((t), (id), (count), (labels), __LINE__)
AvBuckets *av_buckets_(AvTracer *t, const char *id, int count, const char *const *labels, int line);

int av_buckets_count(const AvBuckets *b);
int av_buckets_size(const AvBuckets *b, int bucket);
int av_buckets_peek_key(const AvBuckets *b, int bucket, int i);
int av_buckets_value(const AvBuckets *b, int bucket, int i);

#define av_buckets_probe(b, bucket) av_buckets_probe_((b), (bucket), __LINE__)
// The key of entry i, recorded as a read.
#define av_buckets_key(b, bucket, i) av_buckets_key_((b), (bucket), (i), __LINE__)
// Add an entry at the end of the bucket, with or without a value and a label shown in place of the key.
#define av_buckets_put(b, bucket, key) av_buckets_put_((b), (bucket), (key), false, 0, NULL, __LINE__)
#define av_buckets_put_value(b, bucket, key, value) av_buckets_put_((b), (bucket), (key), true, (value), NULL, __LINE__)
#define av_buckets_put_label(b, bucket, key, label) av_buckets_put_((b), (bucket), (key), false, 0, (label), __LINE__)
#define av_buckets_put_value_label(b, bucket, key, value, label) \
  av_buckets_put_((b), (bucket), (key), true, (value), (label), __LINE__)
#define av_buckets_set_value(b, bucket, i, value) av_buckets_set_value_((b), (bucket), (i), (value), __LINE__)
#define av_buckets_remove(b, bucket, i) av_buckets_remove_((b), (bucket), (i), __LINE__)
#define av_buckets_mark(b, bucket, state) av_buckets_mark_((b), (bucket), (state), __LINE__)
// Replace the table with `count` empty buckets. Save the entries first.
#define av_buckets_resize(b, count) av_buckets_resize_((b), (count), __LINE__)
void av_buckets_probe_(AvBuckets *b, int bucket, int line);
int av_buckets_key_(AvBuckets *b, int bucket, int i, int line);
void av_buckets_put_(AvBuckets *b, int bucket, int key, bool has_value, int value, const char *label, int line);
void av_buckets_set_value_(AvBuckets *b, int bucket, int i, int value, int line);
void av_buckets_remove_(AvBuckets *b, int bucket, int i, int line);
void av_buckets_mark_(AvBuckets *b, int bucket, const char *state, int line);
void av_buckets_resize_(AvBuckets *b, int count, int line);

// -- plane --------------------------------------------------------------------------------

typedef struct AvPlane AvPlane;
// A function sampled over the plane: f(context, x, y).
typedef double (*AvField)(void *context, double x, double y);

// Points in two dimensions. `spec` gives x_min, x_max, y_min, y_max and optional axis labels.
#define av_plane(t, id, spec) av_plane_((t), (id), (spec), __LINE__)
AvPlane *av_plane_(AvTracer *t, const char *id, const AvJson *spec, int line);

double av_plane_x_min(const AvPlane *p);
double av_plane_x_max(const AvPlane *p);
double av_plane_y_min(const AvPlane *p);
double av_plane_y_max(const AvPlane *p);
// Where a point is.
double av_plane_x(const AvPlane *p, int point);
double av_plane_y(const AvPlane *p, int point);

// Show f(context, x, y) over the plane, sampled on a cols-by-rows lattice that includes the edges.
// With relief the field is a landscape and points sit on its surface. The _scaled form fixes the
// colour scale to lo..hi instead of fitting it to the field's own range.
#define av_plane_field(p, cols, rows, f, context, relief) \
  av_plane_field_((p), (cols), (rows), (f), (context), (relief), false, 0, 0, __LINE__)
#define av_plane_field_scaled(p, cols, rows, f, context, relief, lo, hi) \
  av_plane_field_((p), (cols), (rows), (f), (context), (relief), true, (lo), (hi), __LINE__)
// Add a point and return its number; the _labelled form takes a label (or NULL) and a shape, "dot" or "diamond".
#define av_plane_add(p, x, y) av_plane_add_((p), (x), (y), NULL, "dot", __LINE__)
#define av_plane_add_labelled(p, x, y, label, shape) av_plane_add_((p), (x), (y), (label), (shape), __LINE__)
#define av_plane_move(p, point, x, y) av_plane_move_((p), (point), (x), (y), __LINE__)
// Remove points or give them a state, one or several in one step.
#define av_plane_remove(p, point) av_plane_remove_all_((p), (int[]){(point)}, 1, __LINE__)
#define av_plane_remove_all(p, points, n) av_plane_remove_all_((p), (points), (n), __LINE__)
#define av_plane_mark(p, point, state) av_plane_mark_all_((p), (int[]){(point)}, 1, (state), __LINE__)
#define av_plane_mark_all(p, points, n, state) av_plane_mark_all_((p), (points), (n), (state), __LINE__)
// Put the point in a numbered group, shown as a colour; av_plane_ungroup puts it in none.
#define av_plane_group(p, point, group) av_plane_group_((p), (point), true, (group), __LINE__)
#define av_plane_ungroup(p, point) av_plane_group_((p), (point), false, 0, __LINE__)
// The function being optimised was evaluated at the point.
#define av_plane_probe(p, point) av_plane_probe_((p), (point), __LINE__)
// Two points are being compared, measured or combined.
#define av_plane_pair(p, a, b) av_plane_pair_((p), (a), (b), __LINE__)
// A named line through n positions, given as 2n numbers x0, y0, x1, y1, ...; `state` colours it or is NULL.
// It replaces any earlier path of that name; n = 0 removes it. The _filled form shades the region it
// encloses (and is closed).
#define av_plane_path(p, name, xy, n, closed, state) \
  av_plane_path_((p), (name), (xy), (n), (closed), (state), false, __LINE__)
#define av_plane_filled_path(p, name, xy, n, state) av_plane_path_((p), (name), (xy), (n), true, (state), true, __LINE__)
// One more position at the end of a named path.
#define av_plane_extend(p, name, x, y) av_plane_extend_((p), (name), (x), (y), __LINE__)
void av_plane_field_(AvPlane *p, int cols, int rows, AvField f, void *context, bool relief, bool scaled, double lo,
                     double hi, int line);
int av_plane_add_(AvPlane *p, double x, double y, const char *label, const char *shape, int line);
void av_plane_move_(AvPlane *p, int point, double x, double y, int line);
void av_plane_remove_all_(AvPlane *p, const int *points, int n, int line);
void av_plane_mark_all_(AvPlane *p, const int *points, int n, const char *state, int line);
void av_plane_group_(AvPlane *p, int point, bool has_group, int group, int line);
void av_plane_probe_(AvPlane *p, int point, int line);
void av_plane_pair_(AvPlane *p, int a, int b, int line);
void av_plane_path_(AvPlane *p, const char *name, const double *xy, int n, bool closed, const char *state, bool fill,
                    int line);
void av_plane_extend_(AvPlane *p, const char *name, double x, double y, int line);

// -- plot ---------------------------------------------------------------------------------

typedef struct AvPlot AvPlot;

// Options for a chart. A logarithmic vertical axis; a fixed vertical range y_min..y_max, used when
// either is non-zero; and the series drawn as step functions:
//     (AvPlotOptions){.log_y = true, .y_min = 1, .y_max = 1000, .steps = steps, .step_count = 1}
typedef struct {
  bool log_y;
  double y_min;
  double y_max;
  const char *const *steps;
  int step_count;
} AvPlotOptions;

// A line chart with the named series. The axis labels may be NULL.
#define av_plot(t, id, series, n, x_label, y_label) \
  av_plot_((t), (id), (series), (n), (x_label), (y_label), (AvPlotOptions){0}, __LINE__)
#define av_plot_with(t, id, series, n, x_label, y_label, options) \
  av_plot_((t), (id), (series), (n), (x_label), (y_label), (options), __LINE__)
AvPlot *av_plot_(AvTracer *t, const char *id, const char *const *series, int n, const char *x_label,
                 const char *y_label, AvPlotOptions options, int line);

#define av_plot_add(c, series, x, y) av_plot_add_((c), (series), (x), (y), __LINE__)
// A named horizontal line at height y, replacing any earlier one of that name; av_plot_clear_reference removes it.
#define av_plot_reference(c, name, y) av_plot_reference_((c), (name), true, (y), __LINE__)
#define av_plot_clear_reference(c, name) av_plot_reference_((c), (name), false, 0, __LINE__)
void av_plot_add_(AvPlot *c, const char *series, double x, double y, int line);
void av_plot_reference_(AvPlot *c, const char *name, bool has_y, double y, int line);

// -- network ------------------------------------------------------------------------------

typedef struct AvNet AvNet;

// A layered, fully connected neural network with layers[k] neurons in layer k. `inputs` and
// `outputs` name the first and last layers' neurons, or are NULL.
#define av_net(t, id, layers, nlayers, inputs, ninputs, outputs, noutputs) \
  av_net_((t), (id), (layers), (nlayers), (inputs), (ninputs), (outputs), (noutputs), __LINE__)
AvNet *av_net_(AvTracer *t, const char *id, const int *layers, int nlayers, const char *const *inputs, int ninputs,
               const char *const *outputs, int noutputs, int line);

// The connections into `layer`: `weights` is rows x cols, row-major, weights[j * cols + i] from
// neuron i of the layer before to neuron j; `biases` has one per row.
#define av_net_set_weights(n, layer, weights, rows, cols, biases) \
  av_net_set_weights_((n), (layer), (weights), (rows), (cols), (biases), __LINE__)
// The outputs of a layer (pulses run forward), or its error signal (pulses run backward).
#define av_net_activate(n, layer, values, count) av_net_activate_((n), (layer), (values), (count), __LINE__)
#define av_net_error(n, layer, values, count) av_net_error_((n), (layer), (values), (count), __LINE__)
// Outputs and errors no longer shown.
#define av_net_clear(n) av_net_clear_((n), __LINE__)
void av_net_set_weights_(AvNet *n, int layer, const double *weights, int rows, int cols, const double *biases, int line);
void av_net_activate_(AvNet *n, int layer, const double *values, int count, int line);
void av_net_error_(AvNet *n, int layer, const double *values, int count, int line);
void av_net_clear_(AvNet *n, int line);

// -- text ---------------------------------------------------------------------------------

typedef struct AvText AvText;

// A string of printable ASCII characters, drawn as a row of tiles. The text is copied.
#define av_text(t, id, text) av_text_((t), (id), (text), __LINE__)
AvText *av_text_(AvTracer *t, const char *id, const char *text, int line);

int av_text_size(const AvText *s);
// Character i, untraced.
char av_text_peek(const AvText *s, int i);
// The whole string, untraced. It changes as the text is edited.
const char *av_text_str(const AvText *s);

#define av_text_get(s, i) av_text_get_((s), (i), __LINE__)
// Is s[i] the same as other[j]? other may be s.
#define av_text_equal(s, i, other, j) av_text_equal_((s), (i), (other), (j), __LINE__)
// Draw this text under another, its first character below position offset.
#define av_text_align(s, under, offset) av_text_align_((s), (under), (offset), __LINE__)
#define av_text_append(s, text) av_text_append_((s), (text), __LINE__)
// Replace `count` characters from i with `text`.
#define av_text_splice(s, i, count, text) av_text_splice_((s), (i), (count), (text), __LINE__)
#define av_text_set(s, i, ch) av_text_splice_((s), (i), 1, (char[]){(ch), '\0'}, __LINE__)
#define av_text_insert(s, i, text) av_text_splice_((s), (i), 0, (text), __LINE__)
#define av_text_remove(s, i, count) av_text_splice_((s), (i), (count), "", __LINE__)
#define av_text_clear(s) av_text_splice_((s), 0, av_text_size(s), "", __LINE__)
#define av_text_mark(s, i, state) av_text_mark_((s), (i), (state), __LINE__)
#define av_text_range(s, name, lo, hi) av_text_range_((s), (name), (lo), (hi), __LINE__)
#define av_text_pointer(s, name, i) av_text_pointer_((s), (name), (i), __LINE__)
char av_text_get_(AvText *s, int i, int line);
bool av_text_equal_(AvText *s, int i, const AvText *other, int j, int line);
void av_text_align_(AvText *s, const AvText *under, int offset, int line);
void av_text_append_(AvText *s, const char *text, int line);
void av_text_splice_(AvText *s, int i, int count, const char *text, int line);
void av_text_mark_(AvText *s, int i, const char *state, int line);
void av_text_range_(AvText *s, const char *name, int lo, int hi, int line);
void av_text_pointer_(AvText *s, const char *name, int i, int line);

// -- pegs ---------------------------------------------------------------------------------

typedef struct AvPegs AvPegs;

// Pegs with the given names and `discs` discs of sizes 1 to `discs` on the first, largest at the bottom.
#define av_pegs(t, id, names, n, discs) av_pegs_((t), (id), (names), (n), (discs), __LINE__)
AvPegs *av_pegs_(AvTracer *t, const char *id, const char *const *names, int n, int discs, int line);
int av_pegs_count(const AvPegs *p);
int av_pegs_height(const AvPegs *p, int peg);
// The size of the top disc, or 0 if the peg is empty.
int av_pegs_top(const AvPegs *p, int peg);
// Move the top disc of one peg onto another. A disc may not go on a smaller one.
#define av_pegs_move(p, from, to) av_pegs_move_((p), (from), (to), __LINE__)
void av_pegs_move_(AvPegs *p, int from, int to, int line);

// -- queues, stacks, lists and priority queues --------------------------------------------
// `of` names the graph or grid whose nodes or cells the values refer to, or is NULL. The symbol_
// kinds hold short strings instead of integers; the strings are copied.

typedef struct AvQueue AvQueue;
typedef struct AvStack AvStack;
typedef struct AvList AvList;
typedef struct AvPriorityQueue AvPriorityQueue;
typedef struct AvSymbolQueue AvSymbolQueue;
typedef struct AvSymbolStack AvSymbolStack;
typedef struct AvSymbolList AvSymbolList;
typedef struct AvSymbolPriorityQueue AvSymbolPriorityQueue;

#define av_queue(t, id, of) av_queue_((t), (id), (of), __LINE__)
#define av_stack(t, id, of) av_stack_((t), (id), (of), __LINE__)
#define av_list(t, id, of) av_list_((t), (id), (of), __LINE__)
// Pops the smallest priority; ties go to the smaller value, then to the earlier push.
#define av_priority_queue(t, id, of) av_priority_queue_((t), (id), (of), __LINE__)
#define av_symbol_queue(t, id) av_symbol_queue_((t), (id), __LINE__)
#define av_symbol_stack(t, id) av_symbol_stack_((t), (id), __LINE__)
#define av_symbol_list(t, id) av_symbol_list_((t), (id), __LINE__)
// Ties go to the string that comes first by character code (strcmp), then to the earlier push.
#define av_symbol_priority_queue(t, id) av_symbol_priority_queue_((t), (id), __LINE__)
AvQueue *av_queue_(AvTracer *t, const char *id, const char *of, int line);
AvStack *av_stack_(AvTracer *t, const char *id, const char *of, int line);
AvList *av_list_(AvTracer *t, const char *id, const char *of, int line);
AvPriorityQueue *av_priority_queue_(AvTracer *t, const char *id, const char *of, int line);
AvSymbolQueue *av_symbol_queue_(AvTracer *t, const char *id, int line);
AvSymbolStack *av_symbol_stack_(AvTracer *t, const char *id, int line);
AvSymbolList *av_symbol_list_(AvTracer *t, const char *id, int line);
AvSymbolPriorityQueue *av_symbol_priority_queue_(AvTracer *t, const char *id, int line);

int av_queue_size(const AvQueue *q);
bool av_queue_empty(const AvQueue *q);
int av_queue_front(const AvQueue *q);
#define av_queue_push(q, value) av_queue_push_((q), (value), __LINE__)
#define av_queue_pop(q) av_queue_pop_((q), __LINE__)
void av_queue_push_(AvQueue *q, int value, int line);
int av_queue_pop_(AvQueue *q, int line);

int av_stack_size(const AvStack *s);
bool av_stack_empty(const AvStack *s);
int av_stack_top(const AvStack *s);
#define av_stack_push(s, value) av_stack_push_((s), (value), __LINE__)
#define av_stack_pop(s) av_stack_pop_((s), __LINE__)
void av_stack_push_(AvStack *s, int value, int line);
int av_stack_pop_(AvStack *s, int line);

// A list only grows.
int av_list_size(const AvList *l);
bool av_list_empty(const AvList *l);
int av_list_get(const AvList *l, int i);
const int *av_list_values(const AvList *l);
#define av_list_append(l, value) av_list_append_((l), (value), __LINE__)
void av_list_append_(AvList *l, int value, int line);

int av_priority_queue_size(const AvPriorityQueue *q);
bool av_priority_queue_empty(const AvPriorityQueue *q);
double av_priority_queue_min_priority(const AvPriorityQueue *q);
#define av_priority_queue_push(q, value, priority) av_priority_queue_push_((q), (value), (priority), __LINE__)
#define av_priority_queue_pop(q) av_priority_queue_pop_((q), __LINE__)
void av_priority_queue_push_(AvPriorityQueue *q, int value, double priority, int line);
int av_priority_queue_pop_(AvPriorityQueue *q, int line);

int av_symbol_queue_size(const AvSymbolQueue *q);
bool av_symbol_queue_empty(const AvSymbolQueue *q);
const char *av_symbol_queue_front(const AvSymbolQueue *q);
#define av_symbol_queue_push(q, value) av_symbol_queue_push_((q), (value), __LINE__)
#define av_symbol_queue_pop(q) av_symbol_queue_pop_((q), __LINE__)
void av_symbol_queue_push_(AvSymbolQueue *q, const char *value, int line);
const char *av_symbol_queue_pop_(AvSymbolQueue *q, int line);

int av_symbol_stack_size(const AvSymbolStack *s);
bool av_symbol_stack_empty(const AvSymbolStack *s);
const char *av_symbol_stack_top(const AvSymbolStack *s);
#define av_symbol_stack_push(s, value) av_symbol_stack_push_((s), (value), __LINE__)
#define av_symbol_stack_pop(s) av_symbol_stack_pop_((s), __LINE__)
void av_symbol_stack_push_(AvSymbolStack *s, const char *value, int line);
const char *av_symbol_stack_pop_(AvSymbolStack *s, int line);

int av_symbol_list_size(const AvSymbolList *l);
bool av_symbol_list_empty(const AvSymbolList *l);
const char *av_symbol_list_get(const AvSymbolList *l, int i);
const char *const *av_symbol_list_values(const AvSymbolList *l);
#define av_symbol_list_append(l, value) av_symbol_list_append_((l), (value), __LINE__)
void av_symbol_list_append_(AvSymbolList *l, const char *value, int line);

int av_symbol_priority_queue_size(const AvSymbolPriorityQueue *q);
bool av_symbol_priority_queue_empty(const AvSymbolPriorityQueue *q);
double av_symbol_priority_queue_min_priority(const AvSymbolPriorityQueue *q);
#define av_symbol_priority_queue_push(q, value, priority) av_symbol_priority_queue_push_((q), (value), (priority), __LINE__)
#define av_symbol_priority_queue_pop(q) av_symbol_priority_queue_pop_((q), __LINE__)
void av_symbol_priority_queue_push_(AvSymbolPriorityQueue *q, const char *value, double priority, int line);
const char *av_symbol_priority_queue_pop_(AvSymbolPriorityQueue *q, int line);

#endif
