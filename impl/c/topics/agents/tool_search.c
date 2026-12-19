// Tool search: an agent with a large catalogue of tools can put every tool definition in the
// context up front, or keep only a small search tool there, search the catalogue with the words of
// the task, and load the definitions of the best matches alone.
//
// No language model runs here. The task's own wording is used as the search query, where a real
// agent would write the query itself, and each task names the tool it needs so the result can be
// checked. The token counts are illustrative.
#include "algoviz/topic.h"

typedef struct {
  const char *name;
  const char *description;
  int tokens;
} Tool;

typedef struct {
  const char *query;
  const char *needs;
} Task;

typedef struct {
  int up_front;  // context tokens spent on tool definitions with every tool loaded
  int search;    // the same with tool search
  int served;    // tasks that got the tool they need
} Totals;

// The distinct words of a text in order of first appearance, without the ignored ones.
static AvStrs terms(const char *text, const AvStrs *ignore) {
  AvStrs found = {0};
  const char *begin = text;
  for (const char *p = text;; p++) {
    if (*p != '\0' && *p != ' ' && *p != '_') continue;
    if (p > begin) {
      const char *word = av_format("%.*s", (int)(p - begin), begin);
      if (!av_strs_contains(ignore, word) && !av_strs_contains(&found, word)) av_push(&found, word);
    }
    if (*p == '\0') break;
    begin = p + 1;
  }
  return found;
}

// The query's words that also appear in the tool's name or description.
static AvStrs shared_terms(const AvStrs *query, const AvStrs *tool) {
  AvStrs shared = {0};
  for (int w = 0; w < query->len; w++) {
    if (av_strs_contains(tool, query->items[w])) av_push(&shared, query->items[w]);
  }
  return shared;
}

// The `top_k` tools with the highest scores above zero, earlier tool first among equals.
static AvInts best_matches(const AvInts *scores, int top_k) {
  AvInts order = {0};
  for (int tool = 0; tool < scores->len; tool++) {
    int at = order.len;
    while (at > 0 && scores->items[order.items[at - 1]] < scores->items[tool]) at--;
    av_insert(&order, at, tool);
  }
  AvInts best = {0};
  for (int k = 0; k < order.len && k < top_k; k++) {
    if (scores->items[order.items[k]] > 0) av_push(&best, order.items[k]);
  }
  return best;
}

// Serve every task both ways.
static Totals compare(const Tool *tools, int tool_count, const Task *tasks, int task_count, const AvStrs *ignore,
                      int top_k, int search_tool, AvTracer *t) {
  AvStrs names = {0};
  for (int k = 0; k < tool_count; k++) av_push(&names, tools[k].name);
  const char **numbers = AV_NEW(const char *, task_count);
  for (int c = 0; c < task_count; c++) numbers[c] = av_format("task %d", c + 1);
  const char **columns = AV_NEW(const char *, task_count + 1);
  columns[0] = "tokens";
  for (int c = 0; c < task_count; c++) columns[c + 1] = numbers[c];
  AvGrid *catalogue = av_table(t, "catalogue", names.items, tool_count, columns, task_count + 1);
  static const char *const ways[] = {"all tools up front", "tool search"};
  AvGrid *spent = av_table(t, "context tokens", ways, 2, numbers, task_count);
  AvPlot *chart = av_plot(t, "tokens per task", ways, 2, "task", "context tokens");
  int up_front = 0;
  for (int k = 0; k < tool_count; k++) {
    av_grid_set(catalogue, k, 0, tools[k].tokens);
    up_front += tools[k].tokens;
  }
  av_set(t, "all definitions", av_int(up_front));

  Totals totals = {0, 0, 0};
  for (int c = 0; c < task_count; c++) {
    const Task *task = &tasks[c];
    av_set(t, "task", av_str(task->query));
    const AvStrs query = terms(task->query, ignore);
    AvInts scores = {0};
    for (int k = 0; k < tool_count; k++) {
      const Tool *tool = &tools[k];
      av_set(t, "tool", av_str(av_format("%s: %s", tool->name, tool->description)));
      const AvStrs tool_terms = terms(av_format("%s %s", tool->name, tool->description), ignore);
      const AvStrs shared = shared_terms(&query, &tool_terms);
      const char *words = "none";
      for (int w = 0; w < shared.len; w++) words = w == 0 ? shared.items[w] : av_format("%s %s", words, shared.items[w]);
      av_set(t, "shared words", av_str(words));
      const int score = shared.len;
      av_push(&scores, score);
      av_grid_set(catalogue, k, c + 1, score);
    }

    const AvInts loaded = best_matches(&scores, top_k);
    const int needed = av_strs_index(&names, task->needs);
    int cost = search_tool;
    for (int l = 0; l < loaded.len; l++) {
      const int k = loaded.items[l];
      cost += tools[k].tokens;
      av_grid_mark(catalogue, k, c + 1, k == needed ? "target" : "done");
    }
    if (av_ints_contains(&loaded, needed)) {
      totals.served++;
    } else {
      av_grid_mark(catalogue, needed, c + 1, "rejected");
      if (loaded.len > 0) {
        av_notef(t, "Task %d needs %s, but other tools share more words with the task: the wrong definitions are loaded",
                 c + 1, task->needs);
      } else {
        av_notef(t, "Task %d needs %s, but its description shares no word with the task: nothing is loaded", c + 1,
                 task->needs);
      }
    }
    av_grid_set(spent, 0, c, up_front);
    av_grid_set(spent, 1, c, cost);
    av_plot_add(chart, "all tools up front", c + 1, up_front);
    av_plot_add(chart, "tool search", c + 1, cost);
    totals.up_front += up_front;
    totals.search += cost;
  }
  av_set(t, "tool", av_null());
  av_set(t, "shared words", av_null());
  av_set(t, "tokens up front", av_int(totals.up_front));
  av_set(t, "tokens with search", av_int(totals.search));
  av_set(t, "right tool loaded", av_str(av_format("%d of %d tasks", totals.served, task_count)));
  return totals;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Right tool, loaded");
  av_legend(t, "done", "Loaded");
  av_legend(t, "rejected", "Right tool, missed");
  const AvJson *tool_list = av_get(input, "tools");
  const int tool_count = av_len(tool_list);
  Tool *tools = AV_NEW(Tool, tool_count);
  for (int k = 0; k < tool_count; k++) {
    const AvJson *item = av_at(tool_list, k);
    tools[k] = (Tool){av_get_str(item, "name"), av_get_str(item, "description"), (int)av_get_int(item, "tokens")};
  }
  const AvJson *task_list = av_get(input, "tasks");
  const int task_count = av_len(task_list);
  Task *tasks = AV_NEW(Task, task_count);
  for (int c = 0; c < task_count; c++) {
    const AvJson *item = av_at(task_list, c);
    tasks[c] = (Task){av_get_str(item, "query"), av_get_str(item, "needs")};
  }
  AvStrs ignore = {0};
  const AvJson *ignore_list = av_get(input, "ignore");
  for (int w = 0; w < av_len(ignore_list); w++) av_push(&ignore, av_at_str(ignore_list, w));
  compare(tools, tool_count, tasks, task_count, &ignore, (int)av_get_int(input, "top_k"),
          (int)av_get_int(input, "search_tool_tokens"), t);
}

ALGOVIZ_TOPIC("agents/tool-search", run);
