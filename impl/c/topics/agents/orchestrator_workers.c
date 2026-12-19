// Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
// worker reads its material in a context of its own and sends back only a short summary, so the lead's
// context grows by the summaries and not by the reading. Beside them, one agent that does all the
// reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.
#include "algoviz/topic.h"

enum { LEAD = 0 };    // node 0 of the graph and row 0 of the table; worker w is node w and row w
enum { TOKENS = 0 };  // the only column of the table

typedef struct {
  int brief;             // tokens in the lead's instructions to the worker
  const int *documents;  // tokens in each document the worker must read
  int document_count;
  int summary;           // tokens in what the worker sends back
} Subtask;

// The context size of every agent, and whether it has outgrown the context window.
typedef struct {
  AvGrid *table;
  int window;
  int *size;
} Contexts;

// Add tokens to one agent's context.
static void grow(Contexts *contexts, int row, int tokens) {
  contexts->size[row] += tokens;
  av_grid_set(contexts->table, row, TOKENS, contexts->size[row]);
  if (contexts->size[row] > contexts->window && contexts->size[row] - tokens <= contexts->window) {
    av_grid_mark(contexts->table, row, TOKENS, "rejected");  // it no longer fits in the window
  }
}

// Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w. Every
// worker starts with `overhead` tokens of instructions. Return the final context sizes: the lead, each
// worker, then the solo agent.
static int *orchestrate(AvGraph *g, AvGrid *table, AvTracer *t, int task, int window, int overhead,
                        const Subtask *subtasks, int m, int answer) {
  const int solo = m + 1;  // the row of the agent that works alone
  Contexts contexts = {table, window, AV_NEW(int, av_grid_rows(table))};
  av_set(t, "context window", av_int(window));
  av_graph_mark_node(g, LEAD, "active");
  grow(&contexts, LEAD, task);
  grow(&contexts, solo, task);
  for (int w = 1; w <= m; w++) {
    const Subtask *subtask = &subtasks[w - 1];
    grow(&contexts, LEAD, subtask->brief);  // what the lead writes stays in its own context
    av_graph_label_edge(g, LEAD, w, av_format("brief %d", subtask->brief));
    av_graph_mark_node(g, w, "active");
    grow(&contexts, w, overhead + subtask->brief);
    for (int d = 0; d < subtask->document_count; d++) {
      grow(&contexts, w, subtask->documents[d]);  // the reading lands in the worker's context only
      grow(&contexts, solo, subtask->documents[d]);
    }
    grow(&contexts, w, subtask->summary);
    av_graph_label_edge(g, LEAD, w, av_format("summary %d", subtask->summary));
    grow(&contexts, LEAD, subtask->summary);  // all the lead ever sees of the reading
    if (contexts.size[w] > window) {
      av_graph_mark_node(g, w, "rejected");
      av_notef(t,
               "%s needs %d tokens, more than the window of %d: this subtask is too big for one worker and should be "
               "split again",
               av_graph_label(g, w), contexts.size[w], window);
    } else {
      av_graph_mark_node(g, w, "done");
    }
  }
  grow(&contexts, LEAD, answer);
  grow(&contexts, solo, answer);
  av_graph_mark_node(g, LEAD, contexts.size[LEAD] > window ? "rejected" : "done");
  return contexts.size;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Working");
  av_legend(t, "done", "Finished");
  av_legend(t, "rejected", "Over the window");
  AvGraph *g = av_graph(t, "team", av_get(input, "graph"), NULL);
  const int nodes = av_graph_size(g);
  const char **rows = AV_NEW(const char *, nodes + 1);
  for (int v = 0; v < nodes; v++) rows[v] = av_graph_label(g, v);
  rows[nodes] = "solo agent";
  static const char *const columns[] = {"tokens"};
  AvGrid *table = av_table(t, "context", rows, nodes + 1, columns, 1);
  const AvJson *list = av_get(input, "subtasks");
  const int m = av_len(list);
  Subtask *subtasks = AV_NEW(Subtask, m);
  for (int k = 0; k < m; k++) {
    const AvJson *subtask = av_at(list, k);
    subtasks[k] = (Subtask){(int)av_get_int(subtask, "brief"), av_as_ints(av_get(subtask, "documents")),
                            av_len(av_get(subtask, "documents")), (int)av_get_int(subtask, "summary")};
  }
  const int window = (int)av_get_int(input, "window");
  const int *sizes = orchestrate(g, table, t, (int)av_get_int(input, "task"), window, (int)av_get_int(input, "overhead"),
                                 subtasks, m, (int)av_get_int(input, "answer"));
  const int count = nodes + 1;
  const int lead = sizes[LEAD];
  const int solo = sizes[count - 1];
  int total = 0;
  for (int k = 0; k + 1 < count; k++) total += sizes[k];
  const char *verdict;
  if (lead > window) {
    verdict = av_format("both are over the window of %d", window);
  } else if (solo > window) {
    verdict = av_format("only the lead fits the window of %d", window);
  } else {
    verdict = av_format("both fit the window of %d", window);
  }
  av_notef(t, "The lead ends with %d tokens in its context, and one agent doing all the reading itself with %d: %s", lead,
           solo, verdict);
  av_notef(t, "Isolation is not free: the lead and its workers held %d tokens between them, the solo agent %d", total,
           solo);
}

ALGOVIZ_TOPIC("agents/orchestrator-workers", run);
