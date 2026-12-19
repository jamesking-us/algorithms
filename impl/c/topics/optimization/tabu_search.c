// Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.
#include <string.h>

#include "algoviz/topic.h"

static const char *const SIDES[] = {"visited", "target"};  // how each side of the cut is coloured
enum { GAIN = 0, TABU = 1 };                                // the table's columns

// The total weight of the edges whose ends are on different sides.
static int cut_weight(const AvGraph *graph, const int *side) {
  int total = 0;
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge e = av_graph_edge(graph, k);
    if (side[e.u] != side[e.v]) total += (int)e.weight;
  }
  return total;
}

// How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave.
static int gain_of(const AvGraph *graph, const int *side, int v) {
  int gain = 0;
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge e = av_graph_edge(graph, k);
    if (e.u == v || e.v == v) {
      const int other = e.u == v ? e.v : e.u;
      const int w = (int)e.weight;
      gain += side[other] == side[v] ? w : -w;
    }
  }
  return gain;
}

typedef struct {
  AvGraph *graph;
  AvGrid *moves;  // one row per node: what moving it would gain, and until when it may not move
  AvPlot *chart;
  AvTracer *t;
  int n;
  int *side;
  int cut;
  int best;
  int *best_side;
  int *tabu_until;  // node v may not move again before iteration tabu_until[v] + 1
} TabuSearch;

static void tabu_init(TabuSearch *s, AvGraph *graph, AvGrid *moves, AvPlot *chart, AvTracer *t, const int *side) {
  const int n = av_graph_size(graph);
  *s = (TabuSearch){graph, moves, chart, t, n, AV_NEW(int, n), 0, 0, AV_NEW(int, n), AV_NEW(int, n)};
  memcpy(s->side, side, sizeof(int) * (size_t)n);
  s->cut = cut_weight(graph, s->side);
  s->best = s->cut;
  memcpy(s->best_side, s->side, sizeof(int) * (size_t)n);
}

// The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far.
static int choose(TabuSearch *s, int iteration) {
  int chosen = -1;
  int chosen_gain = 0;
  for (int v = 0; v < s->n; v++) {
    const int gain = av_grid_get(s->moves, v, GAIN);
    const bool tabu = iteration <= s->tabu_until[v];
    // Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
    const bool allowed = !tabu || s->cut + gain > s->best;
    if (allowed && (chosen < 0 || gain > chosen_gain)) {
      chosen = v;
      chosen_gain = gain;
    }
  }
  return chosen;
}

// Move v to the other side, update the gains it changes and make moving it back tabu.
static void flip(TabuSearch *s, int v, int iteration, int tenure) {
  s->cut += av_grid_value(s->moves, v, GAIN);
  s->side[v] = 1 - s->side[v];
  av_graph_mark_node(s->graph, v, SIDES[s->side[v]]);
  av_grid_set(s->moves, v, GAIN, -av_grid_value(s->moves, v, GAIN));
  for (int k = 0; k < av_graph_degree(s->graph, v); k++) {
    const int u = av_graph_neighbor(s->graph, v, k);
    const int w = (int)av_graph_weight(s->graph, v, u);
    // The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
    if (s->side[u] == s->side[v]) {
      av_graph_mark_edge(s->graph, v, u, "idle");
      av_grid_set(s->moves, u, GAIN, av_grid_value(s->moves, u, GAIN) + 2 * w);
    } else {
      av_graph_mark_edge(s->graph, v, u, "done");
      av_grid_set(s->moves, u, GAIN, av_grid_value(s->moves, u, GAIN) - 2 * w);
    }
  }
  if (tenure > 0) {
    s->tabu_until[v] = iteration + tenure;
    av_grid_set(s->moves, v, TABU, s->tabu_until[v]);
    av_grid_mark(s->moves, v, TABU, "rejected");
  }
}

// Make `iterations` moves; best_side holds the sides of the best cut seen.
static void search(TabuSearch *s, int iterations, int tenure) {
  av_plot_add(s->chart, "cut", 0, s->cut);
  av_plot_add(s->chart, "best", 0, s->best);
  for (int iteration = 1; iteration <= iterations; iteration++) {
    av_set(s->t, "iteration", av_int(iteration));
    const int v = choose(s, iteration);
    if (v < 0) {
      av_note(s->t, "Every node is tabu: no move is allowed this time");
    } else {
      if (iteration <= s->tabu_until[v]) {
        av_notef(s->t, "Moving %s is tabu, but it beats the best cut so far: aspiration allows it",
                 av_graph_label(s->graph, v));
      } else if (av_grid_value(s->moves, v, GAIN) < 0) {
        av_notef(s->t, "No move improves the cut. Take the least bad one: move %s", av_graph_label(s->graph, v));
      }
      flip(s, v, iteration, tenure);
      av_set(s->t, "cut", av_int(s->cut));
    }
    // Moves made `tenure` iterations ago stop being tabu.
    for (int u = 0; u < s->n; u++) {
      if (s->tabu_until[u] == iteration) {
        av_grid_clear(s->moves, u, TABU);
        av_grid_mark(s->moves, u, TABU, "idle");
      }
    }
    if (s->cut > s->best) {
      s->best = s->cut;
      memcpy(s->best_side, s->side, sizeof(int) * (size_t)s->n);
      av_set(s->t, "best", av_int(s->best));
    }
    av_plot_add(s->chart, "cut", iteration, s->cut);
    av_plot_add(s->chart, "best", iteration, s->best);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *graph = av_graph(t, "graph", av_get(input, "graph"), NULL);
  av_legend(t, "visited", "Side 1");
  av_legend(t, "target", "Side 2");
  av_legend(t, "done", "In the cut");
  av_legend(t, "rejected", "Tabu");
  const int n = av_graph_size(graph);
  const int *side = av_as_ints(av_get(input, "start"));
  for (int v = 0; v < n; v++) av_graph_mark_node(graph, v, SIDES[side[v]]);
  for (int k = 0; k < av_graph_edge_count(graph); k++) {
    const AvEdge e = av_graph_edge(graph, k);
    if (side[e.u] != side[e.v]) av_graph_mark_edge(graph, e.u, e.v, "done");
  }
  const char **labels = AV_NEW(const char *, n);
  for (int v = 0; v < n; v++) labels[v] = av_graph_label(graph, v);
  const char *columns[] = {"gain", "tabu until"};
  AvGrid *moves = av_table(t, "moves", labels, n, columns, 2);
  for (int v = 0; v < n; v++) av_grid_set(moves, v, GAIN, gain_of(graph, side, v));
  const char *series[] = {"cut", "best"};
  AvPlot *chart = av_plot(t, "cut weight", series, 2, "iteration", "weight");
  TabuSearch s;
  tabu_init(&s, graph, moves, chart, t, side);
  av_set(t, "cut", av_int(s.cut));
  av_set(t, "best", av_int(s.best));
  search(&s, (int)av_get_int(input, "iterations"), (int)av_get_int(input, "tenure"));
  const int *best_side = s.best_side;

  if (s.cut < s.best) {
    av_note(t, "Return to the best cut seen");
    for (int v = 0; v < n; v++) {
      if (best_side[v] != s.side[v]) av_graph_mark_node(graph, v, SIDES[best_side[v]]);
    }
    for (int k = 0; k < av_graph_edge_count(graph); k++) {
      const AvEdge e = av_graph_edge(graph, k);
      const bool was_cut = best_side[e.u] != best_side[e.v];
      if (was_cut != (s.side[e.u] != s.side[e.v])) av_graph_mark_edge(graph, e.u, e.v, was_cut ? "done" : "idle");
    }
  }
  av_set(t, "cut", av_int(s.best));
}

ALGOVIZ_TOPIC("optimization/tabu-search", run);
