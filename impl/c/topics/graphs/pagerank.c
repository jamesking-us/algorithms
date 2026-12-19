// PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle.
#include <math.h>

#include "algoviz/topic.h"

#define DAMPING 0.85     // the share of a page's rank that follows its links; the rest is spread over all pages
#define TOLERANCE 0.001  // stop when a round changes the ranks by less than this in total
#define MAX_ROUNDS 100

// Return the rank of every page. The ranks are positive and add up to 1.
static double *pagerank(AvGraph *g, AvTracer *t) {
  int n = av_graph_size(g);
  AvInts *links = AV_NEW(AvInts, n);  // the pages each page links to
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    av_push(&links[edge.u], edge.v);
  }
  for (int u = 0; u < n; u++) {
    if (links[u].len == 0) {
      av_notef(t, "%s links to nothing. Its rank is shared among all pages, as if it linked to every one",
               av_graph_label(g, u));
    }
  }

  double *rank = AV_NEW(double, n);
  for (int u = 0; u < n; u++) rank[u] = 1.0 / n;
  for (int u = 0; u < n; u++) {
    av_graph_set_value(g, u, rank[u]);
  }
  static const char *const series[] = {"total change"};
  AvPlot *chart = av_plot(t, "change", series, 1, "round", "total change");
  av_set(t, "tolerance", av_real(TOLERANCE));
  int rounds = 0;
  double change = 1.0;
  double *new_rank = AV_NEW(double, n);
  while (change >= TOLERANCE && rounds < MAX_ROUNDS) {
    rounds++;
    av_set(t, "round", av_int(rounds));
    double stranded = 0.0;  // rank held by pages with no links
    for (int u = 0; u < n; u++) {
      if (links[u].len == 0) {
        stranded += rank[u];
      }
    }
    // Every page starts the round with the same small amount, whoever links to it.
    double share = (1.0 - DAMPING) / n + DAMPING * stranded / n;
    for (int u = 0; u < n; u++) new_rank[u] = share;
    for (int u = 0; u < n; u++) {
      if (links[u].len > 0) {
        double gift = DAMPING * rank[u] / (double)links[u].len;
        for (int k = 0; k < links[u].len; k++) {
          int v = links[u].items[k];
          if (rounds == 1) {
            av_graph_inspect(g, u, v);
          }
          new_rank[v] += gift;
        }
      }
    }

    change = 0.0;
    for (int u = 0; u < n; u++) {
      change += fabs(new_rank[u] - rank[u]);
      rank[u] = new_rank[u];
      av_graph_set_value(g, u, rank[u]);
    }
    av_plot_add(chart, "total change", rounds, change);
  }

  if (change < TOLERANCE) {
    av_notef(t, "The last round moved less than the tolerance in total: the ranks have settled after %d rounds", rounds);
  }
  return rank;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  pagerank(g, t);
}

ALGOVIZ_TOPIC("graphs/pagerank", run);
