// Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
// expert for every token. Each token is sent only to its two best experts, whose gate weights are
// renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
// a capacity limit sends the overflow to each token's next choice and evens the load.
//
// The gate scores are given in the input and the experts themselves are not run: the routing is the
// real mechanism, the numbers are made up.
#include <math.h>

#include "algoviz/topic.h"

enum { TOP = 2 };  // experts per token

// The experts from highest gate score to lowest; equal scores keep their order.
static AvInts ranking(const AvReals *scores) {
  AvInts order = {0};
  for (int e = 0; e < scores->len; e++) {
    int at = order.len;
    while (at > 0 && scores->items[order.items[at - 1]] < scores->items[e]) at--;
    av_insert(&order, at, e);
  }
  return order;
}

// A softmax over the chosen experts only, in whole percent that add up to 100.
static AvInts weights_of(const AvReals *scores, const AvInts *chosen) {
  AvInts percent = {0};
  if (chosen->len == 0) return percent;
  AvReals raised = {0};
  double total = 0.0;
  for (int k = 0; k < chosen->len; k++) {
    av_push(&raised, av_exp(scores->items[chosen->items[k]] - scores->items[chosen->items[0]]));
    total += av_last(&raised);
  }
  int sum = 0;
  for (int k = 0; k < raised.len; k++) {
    av_push(&percent, (int)floor(raised.items[k] / total * 100.0 + 0.5));
    sum += av_last(&percent);
  }
  percent.items[0] += 100 - sum;  // rounding may leave the sum one off: the best expert absorbs it
  return percent;
}

// Send each token, in order, to its best experts that still have room. Returns each token's experts.
static AvInts *route(AvGrid *gate, const char **names, int capacity, AvGrid *weights, AvArray *load, AvTracer *t) {
  const int tokens = av_grid_rows(gate);
  const int experts = av_grid_cols(gate);
  int *counts = AV_NEW(int, experts > 0 ? experts : 1);
  AvInts *routes = AV_NEW(AvInts, tokens > 0 ? tokens : 1);
  int moved = 0;
  int dropped = 0;
  for (int i = 0; i < tokens; i++) {
    av_set(t, "token", av_str(names[i]));
    AvReals scores = {0};
    for (int e = 0; e < experts; e++) av_push(&scores, av_grid_real_value(gate, i, e));
    AvInts chosen = {0};
    bool overflowed = false;
    const AvInts order = ranking(&scores);
    for (int r = 0; r < order.len; r++) {
      const int e = order.items[r];
      if (chosen.len == TOP) break;
      if (capacity > 0 && counts[e] == capacity) {
        av_grid_mark(gate, i, e, "rejected");  // this expert is full: fall through to the next choice
        overflowed = true;
        continue;
      }
      av_push(&chosen, e);
      av_grid_mark(gate, i, e, overflowed ? "frontier" : "done");
      counts[e]++;
      av_array_set(load, e, counts[e]);
    }
    if (overflowed) {
      moved++;
      av_set(t, "tokens moved to a later choice", av_int(moved));
    }
    if (chosen.len < TOP) {
      dropped += TOP - chosen.len;
      av_set(t, "places left unfilled", av_int(dropped));
    }
    const AvInts percent = weights_of(&scores, &chosen);
    for (int k = 0; k < chosen.len; k++) av_grid_set(weights, i, chosen.items[k], percent.items[k]);
    routes[i] = chosen;
  }
  return routes;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "One of the token's two best experts");
  av_legend(t, "rejected", "Expert full");
  av_legend(t, "frontier", "A later choice, taken after an overflow");
  av_legend(t, "pivot", "Busiest expert");
  AvGrid *gate = av_grid(t, "gate scores", av_get(input, "gate"));
  const AvJson *token_list = av_get(av_get(input, "gate"), "row_labels");
  const AvJson *expert_list = av_get(av_get(input, "gate"), "col_labels");
  const char **tokens = av_as_strs(token_list);
  const char **experts = av_as_strs(expert_list);
  const int count = av_len(expert_list);
  AvGrid *weights = av_table(t, "weights in percent", tokens, av_len(token_list), experts, count);
  int *zeros = AV_NEW(int, count > 0 ? count : 1);
  AvArray *load = av_array(t, "tokens per expert", zeros, count);
  const int capacity = (int)av_get_int(input, "capacity");
  if (capacity > 0) av_set(t, "capacity per expert", av_int(capacity));
  const AvInts *routes = route(gate, tokens, capacity, weights, load, t);
  int busiest = 0;
  for (int e = 0; e < count; e++) {
    if (av_array_peek(load, e) > av_array_peek(load, busiest)) busiest = e;
  }
  int slots = 0;
  for (int i = 0; i < av_grid_rows(gate); i++) slots += routes[i].len;
  if (av_array_peek(load, busiest) * count > slots) av_array_mark(load, busiest, "pivot");
  const char *even = av_format("%d", slots / count);
  if (slots % count != 0) even = av_format("%s or %d", even, slots / count + 1);
  av_notef(t, "%s handles %d of the %d token-expert pairs; an even split would give each expert %s", experts[busiest],
           av_array_peek(load, busiest), slots, even);
}

ALGOVIZ_TOPIC("language-models/mixture-of-experts", run);
