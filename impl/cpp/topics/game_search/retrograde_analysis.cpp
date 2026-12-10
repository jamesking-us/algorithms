// Retrograde analysis: solve a game graph backwards from the end. A position where the player to
// move has no move is lost. Working back along the moves, a position with a move to a lost position
// is won, and a position whose every move leads to a won position is lost; a counter of the moves
// not yet known to lead to a won position finds those. Positions never labelled are draws: from them
// neither player can force a result, and play can go on for ever.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Outcome { kUnknown, kWon, kLost };  // for the player to move

// The outcome of every position of the game graph `g`, whose edges are the moves.
std::vector<Outcome> solve(TracedGraph& g, Tracer& t) {
  const int n = g.size();
  const auto count = static_cast<std::size_t>(n);
  std::vector<std::vector<int>> predecessors(count);  // the positions with a move to each one
  std::vector<int> unresolved(count, 0);  // moves from each position not yet known to lead to a won position
  for (const auto& edge : g.edges()) {
    predecessors[static_cast<std::size_t>(edge.v)].push_back(edge.u);
    unresolved[static_cast<std::size_t>(edge.u)]++;
  }
  std::vector<Outcome> outcome(count, kUnknown);
  TracedQueue resolved = t.queue("resolved", "game");
  for (int u = 0; u < n; u++) {
    const auto at = static_cast<std::size_t>(u);
    g.set_value(u, unresolved[at]);
    if (unresolved[at] == 0) {  // no move at all: the player to move has lost
      outcome[at] = kLost;
      g.mark_node(u, "rejected");
      resolved.push(u);
    }
  }
  while (!resolved.empty()) {
    int v = resolved.pop();
    for (int u : predecessors[static_cast<std::size_t>(v)]) {
      const auto at = static_cast<std::size_t>(u);
      if (outcome[at] != kUnknown) continue;
      g.inspect(u, v);
      if (outcome[static_cast<std::size_t>(v)] == kLost) {  // u can move to v and leave the opponent lost
        outcome[at] = kWon;
        g.mark_node(u, "done");
        g.mark_edge(u, v, "path");
        g.clear_value(u);
        resolved.push(u);
      } else {  // this move hands the opponent a win: one fewer move left to try
        unresolved[at]--;
        g.set_value(u, unresolved[at]);
        if (unresolved[at] == 0) {
          outcome[at] = kLost;
          g.mark_node(u, "rejected");
          resolved.push(u);
        }
      }
    }
  }
  int draws = 0;
  for (int u = 0; u < n; u++) {
    if (outcome[static_cast<std::size_t>(u)] == kUnknown) {
      g.mark_node(u, "frontier");
      draws++;
    }
  }
  if (draws > 0) {
    t.note(std::to_string(draws) +
           " positions are never labelled: each keeps a move that avoids losing, so they are draws");
  } else {
    t.note("Every position is labelled won or lost: this game has no draws");
  }
  return outcome;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Won for the mover");
  t.legend("rejected", "Lost for the mover");
  t.legend("frontier", "Draw");
  t.legend("path", "Winning move");
  TracedGraph game = t.graph("game", input["graph"]);
  solve(game, t);
}

ALGOVIZ_TOPIC("game-search/retrograde-analysis", run)

}  // namespace
