// Retrograde analysis: solve a game graph backwards from the end. A position where the player to
// move has no move is lost. Working back along the moves, a position with a move to a lost position
// is won, and a position whose every move leads to a won position is lost; a counter of the moves
// not yet known to lead to a won position finds those. Positions never labelled are draws: from them
// neither player can force a result, and play can go on for ever.
#include "algoviz/topic.h"

typedef enum { kUnknown, kWon, kLost } Outcome;  // for the player to move

// The outcome of every position of the game graph `g`, whose edges are the moves.
static Outcome *solve(AvGraph *g, AvTracer *t) {
  const int n = av_graph_size(g);
  AvInts *predecessors = AV_NEW(AvInts, n);  // the positions with a move to each one
  int *unresolved = AV_NEW(int, n);  // moves from each position not yet known to lead to a won position
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    const AvEdge edge = av_graph_edge(g, k);
    av_push(&predecessors[edge.v], edge.u);
    unresolved[edge.u]++;
  }
  Outcome *outcome = AV_NEW(Outcome, n);  // all kUnknown
  AvQueue *resolved = av_queue(t, "resolved", "game");
  for (int u = 0; u < n; u++) {
    av_graph_set_value(g, u, unresolved[u]);
    if (unresolved[u] == 0) {  // no move at all: the player to move has lost
      outcome[u] = kLost;
      av_graph_mark_node(g, u, "rejected");
      av_queue_push(resolved, u);
    }
  }
  while (!av_queue_empty(resolved)) {
    const int v = av_queue_pop(resolved);
    for (int k = 0; k < predecessors[v].len; k++) {
      const int u = predecessors[v].items[k];
      if (outcome[u] != kUnknown) continue;
      av_graph_inspect(g, u, v);
      if (outcome[v] == kLost) {  // u can move to v and leave the opponent lost
        outcome[u] = kWon;
        av_graph_mark_node(g, u, "done");
        av_graph_mark_edge(g, u, v, "path");
        av_graph_clear_value(g, u);
        av_queue_push(resolved, u);
      } else {  // this move hands the opponent a win: one fewer move left to try
        unresolved[u]--;
        av_graph_set_value(g, u, unresolved[u]);
        if (unresolved[u] == 0) {
          outcome[u] = kLost;
          av_graph_mark_node(g, u, "rejected");
          av_queue_push(resolved, u);
        }
      }
    }
  }
  int draws = 0;
  for (int u = 0; u < n; u++) {
    if (outcome[u] == kUnknown) {
      av_graph_mark_node(g, u, "frontier");
      draws++;
    }
  }
  if (draws > 0) {
    av_notef(t, "%d positions are never labelled: each keeps a move that avoids losing, so they are draws", draws);
  } else {
    av_note(t, "Every position is labelled won or lost: this game has no draws");
  }
  return outcome;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Won for the mover");
  av_legend(t, "rejected", "Lost for the mover");
  av_legend(t, "frontier", "Draw");
  av_legend(t, "path", "Winning move");
  AvGraph *game = av_graph(t, "game", av_get(input, "graph"), NULL);
  solve(game, t);
}

ALGOVIZ_TOPIC("game-search/retrograde-analysis", run);
