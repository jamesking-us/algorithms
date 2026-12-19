// Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
// context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
// out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
// sender's taint to the receiver. A call that would give one context all three flags is blocked.
#include "algoviz/topic.h"

enum { PRIVATE = 1, UNTRUSTED = 2, EXTERNAL = 4 };  // the three flags, as bits
enum { ALL = PRIVATE | UNTRUSTED | EXTERNAL };
static const char *const TAINT_STATE[] = {"visited", "target", "frontier", "pivot"};  // taint 0, private, untrusted, both
static const char *const FLAG_STATE[] = {"target", "frontier", "tree"};  // how to mark each column of the table

typedef struct {
  const char *name;
  AvStrs tools;
} Context;

typedef struct {
  int by;
  int to;
  const char *tool;
  bool reply;
  int gives;  // the flag the tool's label stands for; 0 for a reply or a tool with no label
} Step;

static int bit(const char *label) {
  if (strcmp(label, "private") == 0) return PRIVATE;
  if (strcmp(label, "untrusted") == 0) return UNTRUSTED;
  if (strcmp(label, "external") == 0) return EXTERNAL;
  return 0;
}

// The data-flow picture: one node per context along the bottom, one per step along the top. A send
// draws data out of its caller's context, a read delivers its result into a context, a reply does both.
static AvJson *session_graph(const Context *contexts, int count, const Step *steps, int step_count) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int j = 0; j < count; j++) {
    AvJson *node = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(node, "label", av_str(contexts[j].name));
    av_json_put(node, "x", av_real((double)(j + 1) / (count + 1)));
    av_json_put(node, "y", av_real(0.8));
  }
  for (int i = 0; i < step_count; i++) {
    const Step *step = &steps[i];
    const int node = count + i;
    AvJson *made = av_json_push(nodes, av_json(av_json_object()));
    av_json_put(made, "label", av_str(av_format("%d %s", i + 1, step->tool)));
    av_json_put(made, "x", av_real((double)(i + 1) / (double)(step_count + 1)));
    av_json_put(made, "y", av_real(0.2));
    if (step->reply || step->gives == EXTERNAL) av_json_push(edges, av_int_list(((int[]){step->by, node}), 2));
    if (step->reply || step->gives != EXTERNAL) av_json_push(edges, av_int_list(((int[]){node, step->to}), 2));
  }
  return spec;
}

// The flags in words, for a note.
static const char *describe(int flags) {
  const char *words = "";
  if (flags & PRIVATE) words = "private data";
  if (flags & UNTRUSTED) words = av_format("%s%suntrusted content", words, words[0] == '\0' ? "" : " and ");
  if (flags & EXTERNAL) words = av_format("%s%sa way out", words, words[0] == '\0' ? "" : " and ");
  return words[0] == '\0' ? "nothing" : words;
}

// Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused"); the flags
// each context ends with are left in `flags`.
static const char **monitor(const Context *contexts, int count, const Step *steps, int step_count, AvGraph *graph,
                            AvGrid *table, AvTracer *t, int *flags) {
  const char **verdicts = AV_NEW(const char *, step_count);
  bool warned = false;  // the first untrusted content to arrive gets a note
  for (int i = 0; i < step_count; i++) {
    const Step *step = &steps[i];
    const int by = step->by;
    const int to = step->to;
    const Context *caller = &contexts[by];
    const char *to_name = contexts[to].name;
    const int node = count + i;
    const int number = i + 1;
    if (step->reply) {
      av_set(t, "step", av_str(av_format("%d: %s replies to %s", number, caller->name, to_name)));
    } else if (to != by) {
      av_set(t, "step", av_str(av_format("%d: %s calls %s, result to %s", number, caller->name, step->tool, to_name)));
    } else {
      av_set(t, "step", av_str(av_format("%d: %s calls %s", number, caller->name, step->tool)));
    }
    av_graph_mark_node(graph, node, "active");
    if (!step->reply && !av_strs_contains(&caller->tools, step->tool)) {
      av_graph_mark_node(graph, node, "rejected");
      av_notef(t, "Step %d: %s has no tool named %s, so the call is refused", number, caller->name, step->tool);
      verdicts[i] = "refused";
      continue;
    }
    // What the step would add: to the caller's flags, and to the flags of the context it delivers to.
    const bool sends = !step->reply && step->gives == EXTERNAL;
    const int to_caller = sends ? EXTERNAL : 0;
    int delivered;
    if (step->reply) {
      delivered = flags[by] & (PRIVATE | UNTRUSTED);  // a reply can carry anything its sender holds
    } else {
      delivered = sends ? 0 : step->gives;
    }
    if (sends || step->reply) av_graph_inspect(graph, by, node);
    if (!sends) av_graph_inspect(graph, node, to);
    const int after_by = flags[by] | to_caller | (to == by ? delivered : 0);
    const int after_to = flags[to] | delivered | (to == by ? to_caller : 0);
    if (after_by == ALL || after_to == ALL) {
      const int victim = after_by == ALL ? by : to;
      const int held = flags[victim];
      av_graph_mark_node(graph, node, "rejected");
      av_notef(t, "Step %d is blocked: %s already holds %s, and this would add %s: all three", number,
               contexts[victim].name, describe(held), describe(ALL & ~held));
      verdicts[i] = "blocked";
      continue;
    }
    if (sends || step->reply) av_graph_mark_edge(graph, by, node, TAINT_STATE[flags[by] & (PRIVATE | UNTRUSTED)]);
    if (!sends) av_graph_mark_edge(graph, node, to, TAINT_STATE[delivered]);
    const int changes[2][2] = {{by, after_by}, {to, after_to}};
    for (int c = 0; c < 2; c++) {
      const int context = changes[c][0];
      const int after = changes[c][1];
      const int gained = after & ~flags[context];
      for (int column = 0; column < 3; column++) {
        if (gained & (1 << column)) {
          av_grid_set_text(table, context, column, "yes");
          av_grid_mark(table, context, column, FLAG_STATE[column]);
        }
      }
      if (gained & (PRIVATE | UNTRUSTED)) av_graph_mark_node(graph, context, TAINT_STATE[after & (PRIVATE | UNTRUSTED)]);
      if ((gained & UNTRUSTED) && !warned) {
        warned = true;
        av_notef(t,
                 "%s now holds untrusted content: whatever it does next may be steered by instructions hidden in that "
                 "content",
                 contexts[context].name);
      }
      flags[context] = after;
    }
    av_graph_mark_node(graph, node, "done");
    verdicts[i] = "allowed";
  }
  return verdicts;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Allowed");
  av_legend(t, "rejected", "Blocked");
  av_legend(t, "target", "Private data");
  av_legend(t, "frontier", "Untrusted content");
  av_legend(t, "pivot", "Private and untrusted");
  av_legend(t, "tree", "Sends out");
  av_legend(t, "visited", "No taint");
  const AvJson *context_list = av_get(input, "contexts");
  const int count = av_len(context_list);
  Context *contexts = AV_NEW(Context, count);
  AvStrs names = {0};
  for (int j = 0; j < count; j++) {
    const AvJson *context = av_at(context_list, j);
    contexts[j].name = av_get_str(context, "name");
    const AvJson *tools = av_get(context, "tools");
    for (int k = 0; k < av_len(tools); k++) av_push(&contexts[j].tools, av_at_str(tools, k));
    av_push(&names, contexts[j].name);
  }
  const AvJson *step_list = av_get(input, "steps");
  const int step_count = av_len(step_list);
  Step *steps = AV_NEW(Step, step_count);
  const AvJson *known_tools = av_get(input, "tools");
  for (int i = 0; i < step_count; i++) {
    const AvJson *step = av_at(step_list, i);
    const char *tool = av_get_str(step, "tool");
    int gives = 0;
    for (int k = 0; k < av_len(known_tools); k++) {
      const AvJson *known = av_at(known_tools, k);
      if (strcmp(av_get_str(known, "name"), tool) == 0) gives = bit(av_get_str(known, "gives"));
    }
    const int by = av_strs_index(&names, av_get_str(step, "by"));
    const int to = av_strs_index(&names, av_get_str(step, "to"));
    if (by < 0 || to < 0) av_fail("step %d names a context that does not exist", i + 1);
    steps[i] = (Step){by, to, tool, strcmp(tool, "reply") == 0, gives};
  }
  AvGraph *graph = av_graph(t, "data flow", session_graph(contexts, count, steps, step_count), NULL);
  static const char *const columns[] = {"private data", "untrusted content", "sends out"};
  AvGrid *table = av_table(t, "flags", names.items, count, columns, 3);
  int *flags = AV_NEW(int, count);
  const char **verdicts = monitor(contexts, count, steps, step_count, graph, table, t, flags);
  int allowed = 0;
  for (int i = 0; i < step_count; i++) {
    if (strcmp(verdicts[i], "allowed") == 0) allowed++;
  }
  const int stopped = step_count - allowed;
  if (stopped == 0) {
    av_note(t, "Every step was allowed: no context ever held all three");
  } else {
    av_notef(t, "Steps stopped: %d of %d. No context ever held all three", stopped, step_count);
  }
}

ALGOVIZ_TOPIC("agents/lethal-trifecta", run);
