// Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
// check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
// steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.
#include <ctype.h>

#include "algoviz/topic.h"

enum { IN = 0, OUT = 1, GATE = 2 };  // the columns of the calls table

typedef AvStrs Words;

typedef struct {
  const char *op;  // what the stand-in call does: "first", "upper", "append", "drop" or "swap"
  int n;
  const char *text;
  const char *to;
  const char *gate;  // the check after it: "max", "min", "has", "lacks" or "none"
  int gate_n;
  const char *gate_word;
} Step;

typedef struct {
  int stopped;  // the number of the step whose gate failed, 0 if none did
  const char *output;
  int tokens;
} Outcome;

static Words split(const char *text) {
  Words words = {0};
  const char *p = text;
  while (*p) {
    while (*p && isspace((unsigned char)*p)) p++;
    const char *begin = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    if (p > begin) av_push(&words, av_format("%.*s", (int)(p - begin), begin));
  }
  return words;
}

static const char *join(const Words *words) {
  const char *out = "";
  for (int k = 0; k < words->len; k++) out = av_format("%s%s%s", out, k > 0 ? " " : "", words->items[k]);
  return out;
}

static bool equal(const char *a, const char *b) { return strcmp(a, b) == 0; }

// The stand-in for one model call: apply the step's rule to the words of the text.
static const char *scripted_step(const Step *step, const char *text) {
  Words words = split(text);
  if (equal(step->op, "first")) {  // keep the first n words, as a crude summary
    if (words.len > step->n) words.len = step->n;
  } else if (equal(step->op, "upper")) {  // capitals, as a headline
    for (int w = 0; w < words.len; w++) {
      char *word = av_strdup(words.items[w]);
      for (char *ch = word; *ch; ch++) *ch = (char)toupper((unsigned char)*ch);
      words.items[w] = word;
    }
  } else if (equal(step->op, "append")) {  // add fixed words at the end
    const Words extra = split(step->text);
    for (int w = 0; w < extra.len; w++) av_push(&words, extra.items[w]);
  } else if (equal(step->op, "drop")) {  // remove every copy of a word
    int kept = 0;
    for (int w = 0; w < words.len; w++) {
      if (!equal(words.items[w], step->text)) words.items[kept++] = words.items[w];
    }
    words.len = kept;
  } else if (equal(step->op, "swap")) {  // replace a word by another
    for (int w = 0; w < words.len; w++) {
      if (equal(words.items[w], step->text)) words.items[w] = step->to;
    }
  }
  return join(&words);
}

// The check after a step: plain code, not a model.
static bool gate_passes(const Step *step, const char *text) {
  const Words words = split(text);
  const int count = words.len;
  if (equal(step->gate, "max")) return count <= step->gate_n;
  if (equal(step->gate, "min")) return count >= step->gate_n;
  if (equal(step->gate, "has")) return av_strs_contains(&words, step->gate_word);
  if (equal(step->gate, "lacks")) return !av_strs_contains(&words, step->gate_word);
  return true;  // "none": no check
}

// A gate as a few words, to label the edge it guards.
static const char *gate_text(const Step *step) {
  if (equal(step->gate, "max")) return av_format("at most %d words", step->gate_n);
  if (equal(step->gate, "min")) return av_format("at least %d words", step->gate_n);
  if (equal(step->gate, "has")) return av_format("has %s", step->gate_word);
  if (equal(step->gate, "lacks")) return av_format("no %s", step->gate_word);
  return "no check";
}

// Run the chain on the text in `data`. Node 0 of the graph is the input, node k the k-th step and the
// last node the output. The outcome gives the step whose gate failed, the text at the end, and the
// tokens used (words read plus words written, over the calls made).
static Outcome prompt_chain(AvGraph *g, AvText *data, AvGrid *calls, AvTracer *t, const Step *steps, int n) {
  for (int k = 0; k < n; k++) av_graph_label_edge(g, k + 1, k + 2, gate_text(&steps[k]));
  av_graph_mark_node(g, 0, "done");
  int tokens = 0;
  for (int k = 0; k < n; k++) {
    const int node = k + 1;
    av_graph_mark_edge(g, node - 1, node, "path");
    av_graph_mark_node(g, node, "active");
    const char *before = av_strdup(av_text_str(data));
    const char *after = scripted_step(&steps[k], before);
    av_text_splice(data, 0, (int)strlen(before), after);
    const int row = av_grid_add_row(calls, av_graph_label(g, node));
    const int read = split(before).len;
    const int written = split(after).len;
    av_grid_set(calls, row, IN, read);
    av_grid_set(calls, row, OUT, written);
    tokens += read + written;
    av_set(t, "tokens used", av_int(tokens));
    if (!gate_passes(&steps[k], after)) {
      av_grid_set_text(calls, row, GATE, "fail");
      av_grid_mark(calls, row, GATE, "rejected");
      av_graph_mark_node(g, node, "rejected");
      av_graph_mark_edge(g, node, node + 1, "rejected");
      const int skipped = n - node;
      if (skipped == 0) {
        av_notef(t, "The gate after %s fails (%s): nothing is delivered", av_graph_label(g, node), gate_text(&steps[k]));
      } else {
        av_notef(t, "The gate after %s fails (%s): the chain stops, and the %d later %s never called",
                 av_graph_label(g, node), gate_text(&steps[k]), skipped, skipped == 1 ? "step is" : "steps are");
      }
      return (Outcome){node, after, tokens};
    }
    av_grid_set_text(calls, row, GATE, "ok");
    av_grid_mark(calls, row, GATE, "done");
    av_graph_mark_node(g, node, "done");
  }
  av_graph_mark_edge(g, n, n + 1, "path");
  av_graph_mark_node(g, n + 1, "done");
  return (Outcome){0, av_strdup(av_text_str(data)), tokens};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Running");
  av_legend(t, "done", "Passed");
  av_legend(t, "rejected", "Stopped at the gate");
  av_legend(t, "path", "Handed on");
  AvGraph *g = av_graph(t, "chain", av_get(input, "graph"), NULL);
  AvText *data = av_text(t, "data", av_get_str(input, "text"));
  static const char *const no_rows[1] = {NULL};
  static const char *const columns[] = {"in", "out", "gate"};
  AvGrid *calls = av_table(t, "calls", no_rows, 0, columns, 3);
  const AvJson *list = av_get(input, "steps");
  const int n = av_len(list);
  Step *steps = AV_NEW(Step, n);
  for (int k = 0; k < n; k++) {
    const AvJson *step = av_at(list, k);
    steps[k] = (Step){av_get_str(step, "op"),   (int)av_get_int(step, "n"),      av_get_str(step, "text"),
                      av_get_str(step, "to"),   av_get_str(step, "gate"),        (int)av_get_int(step, "gate_n"),
                      av_get_str(step, "gate_word")};
  }
  prompt_chain(g, data, calls, t, steps, n);
}

ALGOVIZ_TOPIC("agents/prompt-chaining", run);
