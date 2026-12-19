// Repo map: choose which files of a repository to outline for the model. Files are nodes and an
// edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
// along the references that keeps restarting at the files in the conversation, then take outlines in
// rank order until the token budget is full.
//
// No language model runs here. The graph and the outlines are scripted, and a token is a word.
#include <math.h>

#include "algoviz/topic.h"

static const double DAMPING = 0.85;      // the share of a file's rank that follows its references; the rest restarts
static const double TOLERANCE = 0.0001;  // stop when a round changes the ranks by less than this in total
enum { MAX_ROUNDS = 100, SHOWN_ROUNDS = 2 };  // SHOWN_ROUNDS: rounds recorded in full before the trace skips ahead
static const double CHAT_WEIGHT = 50.0;  // extra restart weight for a file in the conversation; every file has 1 to begin with

typedef struct {
  const char *name;
  const int *files;
  int count;
} Conversation;

// Tokens of an outline, counting a token as a word.
static int count_words(const char *text) {
  int words = 0;
  bool inside = false;
  for (const char *p = text; *p != '\0'; p++) {
    if (*p == ' ') {
      inside = false;
    } else if (!inside) {
      inside = true;
      words++;
    }
  }
  return words;
}

// Where the walk restarts: mostly at the conversation's files, evenly everywhere without any.
static double *restart_weights(int n, const Conversation *conversation) {
  double *weight = AV_NEW(double, n);
  for (int f = 0; f < n; f++) weight[f] = 1.0;
  for (int k = 0; k < conversation->count; k++) {
    weight[conversation->files[k]] += CHAT_WEIGHT;
  }
  double total = 0.0;
  for (int f = 0; f < n; f++) {
    total += weight[f];
  }
  for (int f = 0; f < n; f++) {
    weight[f] = weight[f] / total;
  }
  return weight;
}

// Rank every file. The ranks are positive and add up to 1.
static double *personalised_pagerank(AvGraph *g, const double *restart, AvTracer *t) {
  const int n = av_graph_size(g);
  AvInts *links = AV_NEW(AvInts, n);  // the files each file refers to
  for (int e = 0; e < av_graph_edge_count(g); e++) {
    const AvEdge edge = av_graph_edge(g, e);
    av_push(&links[edge.u], edge.v);
  }
  double *rank = AV_NEW(double, n);
  memcpy(rank, restart, sizeof(double) * (size_t)n);
  for (int u = 0; u < n; u++) {
    av_graph_set_value(g, u, rank[u]);
  }
  int rounds = 0;
  double change = 1.0;
  double *new_rank = AV_NEW(double, n);
  while (change >= TOLERANCE && rounds < MAX_ROUNDS) {
    rounds++;
    if (rounds == SHOWN_ROUNDS + 1) {
      av_note(t, "Each round moves less than the one before. The trace skips ahead to the round where the ranks settle");
      av_pause(t);
    }
    double stranded = 0.0;  // rank held by files that refer to nothing
    for (int u = 0; u < n; u++) {
      if (links[u].len == 0) {
        stranded += rank[u];
      }
    }
    for (int v = 0; v < n; v++) {
      new_rank[v] = (1.0 - DAMPING) * restart[v] + DAMPING * stranded * restart[v];
    }
    for (int u = 0; u < n; u++) {
      if (links[u].len > 0) {
        const double gift = DAMPING * rank[u] / (double)links[u].len;
        for (int k = 0; k < links[u].len; k++) {
          new_rank[links[u].items[k]] += gift;
        }
      }
    }
    change = 0.0;
    for (int u = 0; u < n; u++) {
      change += fabs(new_rank[u] - rank[u]);
      rank[u] = new_rank[u];
      av_graph_set_value(g, u, rank[u]);
    }
  }
  av_resume(t);
  if (rounds > SHOWN_ROUNDS) {
    for (int u = 0; u < n; u++) {
      av_graph_set_value(g, u, rank[u]);
    }
  }
  return rank;
}

// The files from highest rank to lowest, earlier file first among equals.
static AvInts by_rank(const double *rank, int n) {
  AvInts order = {0};
  for (int f = 0; f < n; f++) {
    int at = order.len;
    while (at > 0 && rank[order.items[at - 1]] < rank[f]) {
      at--;
    }
    av_insert(&order, at, f);
  }
  return order;
}

static bool contains_file(const Conversation *conversation, int f) {
  for (int k = 0; k < conversation->count; k++) {
    if (conversation->files[k] == f) return true;
  }
  return false;
}

// For each conversation in turn, the files whose outlines go in the map, best first.
static AvInts *build_maps(AvGraph *g, const char *const *outlines, int budget, const Conversation *conversations,
                          int nconversations, AvTracer *t) {
  const int n = av_graph_size(g);
  int *tokens = AV_NEW(int, n);
  for (int f = 0; f < n; f++) {
    tokens[f] = count_words(outlines[f]);
  }
  const char **labels = AV_NEW(const char *, n);
  for (int f = 0; f < n; f++) {
    labels[f] = av_graph_label(g, f);
  }
  const char **names = AV_NEW(const char *, nconversations);
  for (int c = 0; c < nconversations; c++) {
    names[c] = conversations[c].name;
  }
  AvGrid *ranks = av_table(t, "rank in thousandths", labels, n, names, nconversations);
  const char *no_rows[1] = {NULL};
  const char *map_cols[] = {"conversation", "tokens", "total"};
  AvGrid *repo_map = av_table(t, "repo map", no_rows, 0, map_cols, 3);
  av_set(t, "token budget", av_int(budget));
  AvInts *maps = AV_NEW(AvInts, nconversations);
  for (int c = 0; c < nconversations; c++) {
    const Conversation *conversation = &conversations[c];
    if (c > 0) {
      for (int f = 0; f < n; f++) {
        av_graph_mark_node(g, f, "idle");
      }
    }
    av_set(t, "conversation", av_str(conversation->name));
    for (int k = 0; k < conversation->count; k++) {
      const int f = conversation->files[k];
      av_graph_mark_node(g, f, "target");
      av_grid_mark(ranks, f, c, "target");
    }
    const double *rank = personalised_pagerank(g, restart_weights(n, conversation), t);
    for (int f = 0; f < n; f++) {
      av_grid_set(ranks, f, c, (int)(rank[f] * 1000.0 + 0.5));
    }

    // Take outlines in rank order until the next one does not fit.
    AvInts chosen = {0};
    int used = 0;
    const AvInts order = by_rank(rank, n);
    for (int k = 0; k < order.len; k++) {
      const int f = order.items[k];
      if (contains_file(conversation, f)) {
        continue;  // the model already has the whole file
      }
      const int cost = tokens[f];
      if (used + cost > budget) {
        av_graph_mark_node(g, f, "rejected");
        av_grid_mark(ranks, f, c, "rejected");
        av_notef(t, "%s is next by rank, but its %d tokens would take the map past the budget of %d: the map is full at %d",
                 av_graph_label(g, f), cost, budget, used);
        break;
      }
      used += cost;
      av_push(&chosen, f);
      av_graph_mark_node(g, f, "done");
      av_grid_mark(ranks, f, c, "done");
      const int row = av_grid_add_row(repo_map, outlines[f]);
      av_grid_set(repo_map, row, 0, c + 1);
      av_grid_set(repo_map, row, 1, cost);
      av_grid_set(repo_map, row, 2, used);
    }
    av_set(t, "map tokens", av_int(used));
    maps[c] = chosen;
  }
  return maps;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "In the conversation");
  av_legend(t, "done", "In the map");
  av_legend(t, "rejected", "Does not fit");
  AvGraph *g = av_graph(t, "repo", av_get(input, "graph"), NULL);
  const char **outlines = av_as_strs(av_get(input, "outlines"));
  const AvJson *list = av_get(input, "conversations");
  const int nconversations = av_len(list);
  Conversation *conversations = AV_NEW(Conversation, nconversations);
  for (int c = 0; c < nconversations; c++) {
    const AvJson *item = av_at(list, c);
    conversations[c] = (Conversation){av_get_str(item, "name"), av_as_ints(av_get(item, "files")),
                                      av_len(av_get(item, "files"))};
  }
  build_maps(g, outlines, (int)av_get_int(input, "budget"), conversations, nconversations, t);
}

ALGOVIZ_TOPIC("language-models/repo-map", run);
