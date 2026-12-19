// Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
// records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
// what is left once the stretches covered by its children are taken out, and its tokens add up over its
// subtree. The slowest path follows the longest child down from the root.
#include "algoviz/topic.h"

enum { START = 0, END = 1, TIME = 2, SELF = 3, TOKENS = 4, ALL_TOKENS = 5 };  // the columns of the table

typedef struct {
  int id;
  int parent_id;  // 0 for a root
  const char *name;
  int start;
  int end;
  int tokens;
  int row;          // its row of the table
  AvNode *view;     // its node on screen
  AvInts children;  // positions in the list of spans
  bool orphan;      // true if its parent is not in the trace
  int time;
  int self_time;
  int all_tokens;
} Span;

// Insertion sort by start time; spans that start together stay in input order.
static void by_start(AvInts *children, const Span *spans) {
  for (int i = 1; i < children->len; i++) {
    const int span = children->items[i];
    int j = i;
    while (j > 0 && spans[children->items[j - 1]].start > spans[span].start) {
      children->items[j] = children->items[j - 1];
      j--;
    }
    children->items[j] = span;
  }
}

// Make a span of each record and hang it under its parent. Return the roots, in input order: the
// spans with no parent, and the orphans whose parent is not in the trace.
static AvInts assemble(const AvJson *records, Span *spans, int count, AvNodes *nodes, AvGrid *table, AvTracer *t) {
  for (int row = 0; row < count; row++) {
    const AvJson *record = av_at(records, row);
    Span *span = &spans[row];
    span->id = (int)av_get_int(record, "id");
    span->parent_id = (int)av_get_int(record, "parent");
    span->name = av_get_str(record, "name");
    span->start = (int)av_get_int(record, "start");
    span->end = (int)av_get_int(record, "end");
    span->tokens = (int)av_get_int(record, "tokens");
    span->row = row;
    span->view = av_nodes_create_label(nodes, span->id, span->name);
    av_grid_set(table, row, START, span->start);
    av_grid_set(table, row, END, span->end);
    av_grid_set(table, row, TOKENS, span->tokens);
  }
  AvInts roots = {0};
  for (int i = 0; i < count; i++) {
    Span *span = &spans[i];
    int parent = -1;  // the row of the last span with the parent's id
    for (int k = 0; k < count; k++) {
      if (spans[k].id == span->parent_id) parent = k;
    }
    if (span->parent_id == 0) {
      av_push(&roots, i);
    } else if (parent >= 0) {
      av_push(&spans[parent].children, i);
    } else {
      span->orphan = true;
      av_node_mark(span->view, "rejected");
      av_notef(t, "Span %d (%s) names parent %d, which is not in the trace: it is an orphan, kept as a root of its own",
               span->id, span->name, span->parent_id);
      av_push(&roots, i);
    }
  }
  for (int i = 0; i < count; i++) {
    Span *span = &spans[i];
    if (span->children.len > 0) {
      by_start(&span->children, spans);
      AvNode **views = AV_NEW(AvNode *, span->children.len);
      for (int c = 0; c < span->children.len; c++) views[c] = spans[span->children.items[c]].view;
      av_node_set_children(span->view, views, span->children.len);
    }
  }
  return roots;
}

// Post-order: finish the children, then fill in this span's time, self time and subtree tokens.
static void measure(int at, Span *spans, AvGrid *table) {
  Span *span = &spans[at];
  av_node_mark(span->view, "active");
  span->all_tokens = span->tokens;
  int covered = 0;             // how much of this span its children cover; they may overlap each other
  int reached = span->start;   // the children cover everything up to here, as far as they have been counted
  for (int c = 0; c < span->children.len; c++) {
    const int index = span->children.items[c];
    measure(index, spans, table);
    const Span *child = &spans[index];
    span->all_tokens += child->all_tokens;
    const int begin = child->start < reached ? reached : child->start;
    const int finish = span->end < child->end ? span->end : child->end;
    if (finish > begin) {
      covered += finish - begin;
      reached = finish;
    }
  }
  span->time = span->end - span->start;
  span->self_time = span->time - covered;
  av_grid_set(table, span->row, TIME, span->time);
  av_grid_set(table, span->row, SELF, span->self_time);
  av_grid_set(table, span->row, ALL_TOKENS, span->all_tokens);
  av_node_note(span->view, av_format("%d ms", span->time));
  av_node_mark(span->view, span->orphan ? "rejected" : "visited");
}

// From the root, step into the longest child, until a span spends more time in itself than in any
// one child. Return the spans on the path.
static AvInts slowest_path(int root, Span *spans, AvGrid *table) {
  AvInts path = {0};
  int at = root;
  while (true) {
    Span *span = &spans[at];
    av_push(&path, at);
    av_node_mark(span->view, "path");
    int longest = -1;
    for (int c = 0; c < span->children.len; c++) {
      const int child = span->children.items[c];
      if (longest < 0 || spans[child].time > spans[longest].time) longest = child;
    }
    if (longest < 0 || spans[longest].time < span->self_time) {
      av_grid_mark(table, span->row, SELF, "path");
      return path;
    }
    at = longest;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Orphan");
  av_legend(t, "path", "Slowest path");
  const AvJson *records = av_get(input, "spans");
  const int count = av_len(records);
  AvNodes *nodes = av_nodes(t, "trace", "tree");
  const char **rows = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) {
    const AvJson *record = av_at(records, i);
    rows[i] = av_format("%lld %s", av_get_int(record, "id"), av_get_str(record, "name"));
  }
  static const char *const columns[] = {"start", "end", "time", "self time", "tokens", "all tokens"};
  AvGrid *table = av_table(t, "spans", rows, count, columns, 6);
  Span *spans = AV_NEW(Span, count);
  const AvInts roots = assemble(records, spans, count, nodes, table, t);
  if (roots.len == 0) {
    av_note(t, "No span is a root: the parent links run in a circle");
    return;
  }
  for (int r = 0; r < roots.len; r++) measure(roots.items[r], spans, table);
  const Span *main_span = &spans[roots.items[0]];
  const AvInts path = slowest_path(roots.items[0], spans, table);
  const Span *last = &spans[av_last(&path)];
  av_notef(t, "The run took %d ms and %d tokens. The slowest path ends at span %d (%s), with %d ms of its own",
           main_span->time, main_span->all_tokens, last->id, last->name, last->self_time);
}

ALGOVIZ_TOPIC("agents/trace-tree", run);
