// Routing: classify each incoming request and send it to the handler that specialises in its kind. The
// classifier here is a stand-in for a model: it counts how many of the request's words are on each
// route's keyword list, picks the highest count, and falls back to a default route when no count
// reaches a threshold. Costs are illustrative.
#include <ctype.h>

#include "algoviz/topic.h"

enum { ROUTER = 0 };  // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

typedef AvStrs Words;

typedef struct {
  int *chosen;  // the node chosen for each request
  int cost;
} Routed;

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

// How many of the words are keywords of a route. This is the whole of the stand-in classifier.
static int keyword_score(const Words *words, const Words *keywords) {
  int score = 0;
  for (int w = 0; w < words->len; w++) {
    if (av_strs_contains(keywords, words->items[w])) score++;
  }
  return score;
}

// Route every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler at node v
// charges for one request, and expected[i] is the node request i was meant for.
static Routed route_requests(AvGraph *g, AvGrid *scores, AvTracer *t, const Words *keywords, int m, const int *costs,
                             int min_score, const char *const *requests, const int *expected, int count) {
  const int fallback = m + 1;
  int *handled = AV_NEW(int, m + 2);
  int *chosen = AV_NEW(int, count);
  int cost = 0;
  int wrong = 0;
  int last = -1;
  for (int i = 0; i < count; i++) {
    if (last >= 0) av_graph_mark_node(g, last, "visited");
    const int row = av_grid_add_row(scores, requests[i]);
    const Words words = split(requests[i]);
    int best = fallback;
    int best_score = 0;
    for (int r = 0; r < m; r++) {
      av_graph_inspect(g, ROUTER, r + 1);
      const int score = keyword_score(&words, &keywords[r]);
      av_grid_set(scores, row, r, score);
      if (score > best_score) {  // a tie stays with the earlier route
        best_score = score;
        best = r + 1;
      }
    }
    if (best_score < min_score) best = fallback;  // too little evidence for any route
    av_graph_mark_edge(g, ROUTER, best, "path");
    av_graph_mark_node(g, best, "active");
    av_grid_mark(scores, row, best - 1, "path");
    handled[best]++;
    av_graph_set_value(g, best, handled[best]);
    cost += costs[best];
    av_set(t, "cost", av_int(cost));
    if (best != expected[i]) {
      wrong++;
      av_grid_mark(scores, row, best - 1, "rejected");
      av_notef(t, "Misrouted: this request was meant for %s, but the count sends it to %s", av_graph_label(g, expected[i]),
               av_graph_label(g, best));
    }
    chosen[i] = best;
    last = best;
  }
  int dearest = 0;
  for (int v = 1; v <= m + 1; v++) {
    if (dearest < costs[v]) dearest = costs[v];
  }
  av_notef(t,
           "%d of %d requests reached the handler they were meant for. The cost is %d; sending every request to the "
           "dearest handler would cost %d",
           count - wrong, count, cost, count * dearest);
  return (Routed){chosen, cost};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Chosen route");
  av_legend(t, "active", "Handling");
  av_legend(t, "visited", "Has handled");
  av_legend(t, "rejected", "Misrouted");
  AvGraph *g = av_graph(t, "routes", av_get(input, "graph"), NULL);
  const int size = av_graph_size(g);
  const char **columns = AV_NEW(const char *, size);
  for (int v = 1; v < size; v++) columns[v - 1] = av_graph_label(g, v);
  static const char *const no_rows[1] = {NULL};
  AvGrid *scores = av_table(t, "scores", no_rows, 0, columns, size - 1);
  const AvJson *lists = av_get(input, "keywords");
  const int m = av_len(lists);
  Words *keywords = AV_NEW(Words, m);
  for (int r = 0; r < m; r++) {
    const AvJson *list = av_at(lists, r);
    for (int w = 0; w < av_len(list); w++) av_push(&keywords[r], av_at_str(list, w));
  }
  const AvJson *list = av_get(input, "requests");
  const int count = av_len(list);
  const char **requests = AV_NEW(const char *, count);
  int *expected = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    requests[i] = av_get_str(av_at(list, i), "text");
    expected[i] = (int)av_get_int(av_at(list, i), "expected");
  }
  route_requests(g, scores, t, keywords, m, av_as_ints(av_get(input, "costs")), (int)av_get_int(input, "min_score"),
                 requests, expected, count);
}

ALGOVIZ_TOPIC("agents/routing", run);
