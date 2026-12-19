// Context compaction: a conversation fills a context window one turn at a time. Nothing is done
// until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
// replaced by a short summary; or only the stale tool results are cleared (context editing).
//
// No language model runs here. The summary is a stand-in: `scripted_summary` keeps the turns the
// script flags as decisions, one short line each, and forgets the rest.
#include "algoviz/topic.h"

typedef struct {
  const char *kind;
  int tokens;
  bool is_decision;
  const char *decision;
} Turn;

// Stand-in for a model writing a summary: one line of `line_tokens` tokens per decision kept.
static int scripted_summary(const AvInts *decisions, int line_tokens) { return line_tokens * decisions->len; }

// What the model would be sent: one slot per turn, holding the tokens that turn still costs.
typedef struct {
  Turn *turns;
  int count;
  int window;     // the most tokens the model can be sent
  int threshold;  // compact when the context passes this
  int *held;      // tokens each slot holds now
  int total;
  int lost;  // decisions no longer anywhere in the context
  AvTracer *t;
  int keep_recent;  // the newest turns are never compacted
  int line_tokens;
  int placeholder;  // what a cleared tool result still costs
  AvArray *slots;
  AvInts *remembers;  // the decisions each slot still carries
  int oldest;         // every slot before this one is empty
  int folded;         // the last slot a summary has replaced
} Context;

static Context context_new(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "turns");
  const int count = av_len(list);
  Context c = {0};
  c.count = count;
  c.window = (int)av_get_int(input, "window");
  c.threshold = (int)av_get_int(input, "threshold");
  c.t = t;
  c.keep_recent = (int)av_get_int(input, "keep_recent");
  c.line_tokens = (int)av_get_int(input, "summary_line_tokens");
  c.placeholder = (int)av_get_int(input, "placeholder_tokens");
  c.slots = av_array(t, "context", AV_NEW(int, count), count);
  c.turns = AV_NEW(Turn, count);
  for (int i = 0; i < count; i++) {
    const AvJson *item = av_at(list, i);
    Turn turn = {av_get_str(item, "kind"), (int)av_get_int(item, "tokens"), av_has(item, "decision"), NULL};
    if (turn.is_decision) turn.decision = av_get_str(item, "decision");
    c.turns[i] = turn;
  }
  av_array_extent(c.slots, 0, count);
  c.held = AV_NEW(int, count);
  c.remembers = AV_NEW(AvInts, count);
  c.oldest = 0;
  c.folded = -1;
  return c;
}

// Turn i joins the context.
static void add_turn(Context *c, int i) {
  const Turn *turn = &c->turns[i];
  c->held[i] = turn->tokens;
  c->total += turn->tokens;
  av_array_set(c->slots, i, turn->tokens);
  if (turn->is_decision) {
    c->remembers[i].len = 0;
    av_push(&c->remembers[i], i);
    av_array_mark(c->slots, i, "done");
  } else if (strcmp(turn->kind, "tool") == 0) {
    av_array_mark(c->slots, i, "visited");
  }
}

// Cut slot j down to `keep` tokens.
static void empty_slot(Context *c, int j, int keep) {
  c->total -= c->held[j] - keep;
  c->held[j] = keep;
  av_array_set(c->slots, j, keep);
  av_array_mark(c->slots, j, "rejected");
}

// The decisions slot j carried are gone from the context.
static void forget(Context *c, int j) {
  for (int k = 0; k < c->remembers[j].len; k++) {
    const int d = c->remembers[j].items[k];
    c->lost++;
    av_notef(c->t, "Lost with turn %d: \"%s\"", d, c->turns[d].decision);
  }
  c->remembers[j].len = 0;
}

// Replace everything older than the last `keep_recent` turns by one summary block.
static bool summarise(Context *c, int i) {
  const int cut = i - c->keep_recent;  // the last slot to fold into the summary
  if (cut <= c->folded) return false;
  const int before = c->total;
  AvInts decisions = {0};
  for (int j = c->oldest; j <= cut; j++) {
    AvInts *carried = &c->remembers[j];
    for (int k = 0; k < carried->len; k++) av_push(&decisions, carried->items[k]);
    carried->len = 0;
    if (c->held[j] > 0) empty_slot(c, j, 0);
  }
  const int size = scripted_summary(&decisions, c->line_tokens);
  if (size > 0) {
    c->held[cut] = size;
    c->total += size;
    c->remembers[cut] = decisions;
    av_array_set(c->slots, cut, size);
    av_array_mark(c->slots, cut, "target");
  }
  c->oldest = cut;
  c->folded = cut;
  av_notef(c->t,
           "Over the threshold at %d tokens: everything up to turn %d is replaced by a summary block of %d tokens. "
           "Context is now %d",
           before, cut, size, c->total);
  return true;
}

// Context editing: cut every tool result older than the last `keep_recent` turns down to a placeholder.
static bool clear_tool_results(Context *c, int i) {
  const int before = c->total;
  for (int j = c->oldest; j <= i - c->keep_recent; j++) {
    if (strcmp(c->turns[j].kind, "tool") == 0 && c->held[j] > c->placeholder) {
      empty_slot(c, j, c->placeholder);
      forget(c, j);
    }
  }
  if (c->total == before) return false;
  av_notef(c->t, "Over the threshold at %d tokens: old tool results are cleared, the conversation stays. Context is now %d",
           before, c->total);
  return true;
}

// The window is full: the oldest slots fall out until the rest fits.
static bool truncate_context(Context *c, int i) {
  if (c->total <= c->window) return false;
  const int before = c->total;
  while (c->total > c->window && c->oldest < i) {
    if (c->held[c->oldest] > 0) empty_slot(c, c->oldest, 0);
    forget(c, c->oldest);
    c->oldest++;
  }
  av_notef(c->t, "%d tokens do not fit the window of %d: the oldest turns are dropped. Context is now %d", before,
           c->window, c->total);
  return true;
}

// Play the scripted conversation through the context window with the input's strategy.
static void converse(const AvJson *input, AvTracer *t) {
  const char *strategy = av_get_str(input, "strategy");
  Context context = context_new(input, t);
  const bool none = strcmp(strategy, "none") == 0;
  const char *plain[] = {"context", "window"};
  const char *with_threshold[] = {"context", "threshold", "window"};
  AvPlot *chart = none ? av_plot(t, "context size", plain, 2, "turn", "tokens")
                       : av_plot(t, "context size", with_threshold, 3, "turn", "tokens");
  int decisions = 0;
  for (int i = 0; i < context.count; i++) {
    add_turn(&context, i);
    const bool is_decision = context.turns[i].is_decision;
    if (is_decision) decisions++;
    av_plot_add(chart, "context", i, context.total);
    if (!none) av_plot_add(chart, "threshold", i, context.threshold);
    av_plot_add(chart, "window", i, context.window);
    bool changed = false;
    if (strcmp(strategy, "summarise") == 0 && context.total > context.threshold) {
      changed = summarise(&context, i);
    } else if (strcmp(strategy, "clear-tool-results") == 0 && context.total > context.threshold) {
      changed = clear_tool_results(&context, i);
    }
    if (truncate_context(&context, i)) changed = true;
    if (changed) av_plot_add(chart, "context", i + 0.5, context.total);
    av_set(t, "context tokens", av_int(context.total));
    if (is_decision || changed) {
      av_set(t, "decisions kept", av_str(av_format("%d of %d", decisions - context.lost, decisions)));
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Tool result");
  av_legend(t, "done", "Decision");
  av_legend(t, "target", "Summary");
  av_legend(t, "rejected", "Cleared or dropped");
  converse(input, t);
}

ALGOVIZ_TOPIC("language-models/context-compaction", run);
