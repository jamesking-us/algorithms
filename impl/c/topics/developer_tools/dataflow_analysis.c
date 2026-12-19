// Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
// assignments made earlier may still be in force when control arrives there, by passing sets along the
// edges until nothing changes.
#include "algoviz/topic.h"

// Whether definition d is in a set. A set of definitions is one integer with bit d set when d is in it.
static bool has(int set, int d) { return (set >> d & 1) != 0; }

// Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.
//
// gen[b] holds the definitions block b makes that are still in force at its end;
// kill[b] holds every other definition of a variable that b assigns.
typedef struct {
  AvGraph *graph;
  AvTracer *t;
  int count;
  const char **name;
  const char **variable;
  int *gen;
  int *kill;
  AvInts *predecessors;
  int *into;  // IN: the definitions that may reach the start of each block
  int *out;   // OUT: those that may reach its end
  AvGrid *table;
} ReachingDefinitions;

// One row for the IN set and one for the OUT set of every block; one column for every definition.
static AvGrid *make_table(const AvGraph *graph, const AvJson *definitions, AvTracer *t) {
  const int blocks = av_graph_size(graph);
  const char **rows = AV_NEW(const char *, 2 * blocks + 1);
  for (int block = 0; block < blocks; block++) {
    rows[2 * block] = av_format("IN %s", av_graph_label(graph, block));
    rows[2 * block + 1] = av_format("OUT %s", av_graph_label(graph, block));
  }
  const int n = av_len(definitions);
  const char **columns = AV_NEW(const char *, n + 1);
  for (int d = 0; d < n; d++) {
    columns[d] = av_format("d%d: %s", d + 1, av_get_str(av_at(definitions, d), "text"));
  }
  return av_table(t, "sets", rows, 2 * blocks, columns, n);
}

static void new_analysis(ReachingDefinitions *a, AvGraph *graph, const AvJson *definitions, AvTracer *t) {
  const int blocks = av_graph_size(graph);
  a->graph = graph;
  a->t = t;
  a->count = av_len(definitions);
  a->gen = AV_NEW(int, blocks);
  a->kill = AV_NEW(int, blocks);
  a->predecessors = AV_NEW(AvInts, blocks);
  a->into = AV_NEW(int, blocks);
  a->out = AV_NEW(int, blocks);
  a->table = make_table(graph, definitions, t);
  a->name = AV_NEW(const char *, a->count + 1);
  a->variable = AV_NEW(const char *, a->count + 1);
  int *home = AV_NEW(int, a->count + 1);  // the block each definition is in
  for (int d = 0; d < a->count; d++) {
    a->name[d] = av_format("d%d", d + 1);
    a->variable[d] = av_get_str(av_at(definitions, d), "variable");
    home[d] = (int)av_get_int(av_at(definitions, d), "block");
  }
  for (int d = 0; d < a->count; d++) {
    const int block = home[d];
    for (int other = 0; other < a->count; other++) {
      if (other != d && strcmp(a->variable[other], a->variable[d]) == 0) {
        if (home[other] != block) {
          a->kill[block] |= 1 << other;
        } else if (other < d) {
          a->gen[block] &= ~(1 << other);  // overwritten later in the same block
        }
      }
    }
    a->gen[block] |= 1 << d;
  }
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge edge = av_graph_edge(graph, k);
    av_push(&a->predecessors[edge.v], edge.u);
  }
  for (int block = 0; block < blocks; block++) {
    for (int d = 0; d < a->count; d++) {
      if (has(a->gen[block], d)) {
        av_grid_set_text(a->table, 2 * block + 1, d, "gen");
      } else if (has(a->kill[block], d)) {
        av_grid_set_text(a->table, 2 * block + 1, d, "kill");
        av_grid_mark(a->table, 2 * block + 1, d, "rejected");
      }
    }
  }
}

// Mark the definitions that have just joined a set.
static void show(ReachingDefinitions *a, int row, int before, int after) {
  for (int d = 0; d < a->count; d++) {
    if (has(after, d) && !has(before, d)) {
      av_grid_mark(a->table, row, d, "done");
    }
  }
}

// Process blocks from a worklist until no set changes. Returns how many times a block was processed.
//
// IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] & ~kill[b]). When OUT[b]
// grows, every successor of b has to be looked at again.
static int analyse(ReachingDefinitions *a) {
  const int blocks = av_graph_size(a->graph);
  AvQueue *worklist = av_queue(a->t, "worklist", "cfg");
  bool *queued = AV_NEW(bool, blocks);
  bool *seen = AV_NEW(bool, blocks);
  for (int block = 0; block < blocks; block++) {
    queued[block] = true;
    av_queue_push(worklist, block);
  }
  int processed = 0;
  while (!av_queue_empty(worklist)) {
    const int block = av_queue_pop(worklist);
    queued[block] = false;
    processed++;
    av_set(a->t, "blocks processed", av_int(processed));
    if (seen[block]) {
      av_notef(a->t, "%s again: the OUT set of a block that leads here has grown since it was last processed",
               av_graph_label(a->graph, block));
    }
    seen[block] = true;
    av_graph_mark_node(a->graph, block, "active");

    int arriving = 0;
    for (int k = 0; k < a->predecessors[block].len; k++) {
      const int predecessor = a->predecessors[block].items[k];
      av_graph_inspect(a->graph, predecessor, block);
      arriving |= a->out[predecessor];
    }
    show(a, 2 * block, a->into[block], arriving);
    a->into[block] = arriving;

    const int leaving = a->gen[block] | (arriving & ~a->kill[block]);
    if (leaving != a->out[block]) {
      show(a, 2 * block + 1, a->out[block], leaving);
      a->out[block] = leaving;
      for (int k = 0; k < av_graph_degree(a->graph, block); k++) {
        const int successor = av_graph_neighbor(a->graph, block, k);
        if (!queued[successor]) {
          queued[successor] = true;
          av_queue_push(worklist, successor);
        }
      }
    }
    av_graph_mark_node(a->graph, block, "visited");
  }
  return processed;
}

// Which definitions of each variable may reach the start of a block, in words.
static const char *describe(const ReachingDefinitions *a, int block) {
  const char *parts = "";
  bool *listed = AV_NEW(bool, a->count + 1);
  for (int d = 0; d < a->count; d++) {
    if (listed[d]) {
      continue;
    }
    const char *names = "";
    for (int other = d; other < a->count; other++) {
      if (strcmp(a->variable[other], a->variable[d]) == 0) {
        listed[other] = true;
        if (has(a->into[block], other)) {
          names = av_format("%s%s%s", names, names[0] == '\0' ? "" : " or ", a->name[other]);
        }
      }
    }
    parts = av_format("%s%s", parts, parts[0] == '\0' ? "" : "; ");
    parts = names[0] == '\0' ? av_format("%sno definition of %s", parts, a->variable[d])
                             : av_format("%s%s from %s", parts, a->variable[d], names);
  }
  return av_format("At the start of %s: %s", av_graph_label(a->graph, block), parts);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "In the set");
  av_legend(t, "rejected", "Killed by this block");
  AvGraph *graph = av_graph(t, "cfg", av_get(input, "cfg"), NULL);
  ReachingDefinitions analysis;
  new_analysis(&analysis, graph, av_get(input, "definitions"), t);
  analyse(&analysis);
  av_note(t, describe(&analysis, av_graph_size(graph) - 1));
}

ALGOVIZ_TOPIC("developer-tools/dataflow-analysis", run);
