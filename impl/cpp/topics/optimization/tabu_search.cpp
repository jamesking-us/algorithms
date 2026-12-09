// Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const SIDES[] = {"visited", "target"};  // how each side of the cut is coloured
constexpr int GAIN = 0;                             // the table's columns
constexpr int TABU = 1;

// The total weight of the edges whose ends are on different sides.
int cut_weight(const TracedGraph& graph, const std::vector<int>& side) {
  int total = 0;
  for (const Edge& e : graph.edges()) {
    if (side[e.u] != side[e.v]) total += static_cast<int>(e.weight);
  }
  return total;
}

// How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave.
int gain_of(const TracedGraph& graph, const std::vector<int>& side, int v) {
  int gain = 0;
  for (const Edge& e : graph.edges()) {
    if (e.u == v || e.v == v) {
      const int other = e.u == v ? e.v : e.u;
      const int w = static_cast<int>(e.weight);
      gain += side[other] == side[v] ? w : -w;
    }
  }
  return gain;
}

class TabuSearch {
 public:
  TabuSearch(TracedGraph& graph, TracedGrid& moves, TracedPlot& chart, Tracer& t, std::vector<int> side)
      : graph_(graph), moves_(moves), chart_(chart), t_(t), side(std::move(side)),
        tabu_until_(static_cast<std::size_t>(graph.size()), 0) {
    cut = cut_weight(graph_, this->side);
    best = cut;
    best_side = this->side;
  }

  // The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far.
  int choose(int iteration) {
    int chosen = -1;
    int chosen_gain = 0;
    for (int v = 0; v < graph_.size(); v++) {
      const int gain = moves_.get(v, GAIN);
      const bool tabu = iteration <= tabu_until_[v];
      // Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
      const bool allowed = !tabu || cut + gain > best;
      if (allowed && (chosen < 0 || gain > chosen_gain)) {
        chosen = v;
        chosen_gain = gain;
      }
    }
    return chosen;
  }

  // Move v to the other side, update the gains it changes and make moving it back tabu.
  void flip(int v, int iteration, int tenure) {
    cut += moves_.value(v, GAIN);
    side[v] = 1 - side[v];
    graph_.mark_node(v, SIDES[side[v]]);
    moves_.set(v, GAIN, -moves_.value(v, GAIN));
    for (int u : graph_.neighbors(v)) {
      const int w = static_cast<int>(graph_.weight(v, u));
      // The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
      if (side[u] == side[v]) {
        graph_.mark_edge(v, u, "idle");
        moves_.set(u, GAIN, moves_.value(u, GAIN) + 2 * w);
      } else {
        graph_.mark_edge(v, u, "done");
        moves_.set(u, GAIN, moves_.value(u, GAIN) - 2 * w);
      }
    }
    if (tenure > 0) {
      tabu_until_[v] = iteration + tenure;
      moves_.set(v, TABU, tabu_until_[v]);
      moves_.mark(v, TABU, "rejected");
    }
  }

  // Make `iterations` moves and return the sides of the best cut seen.
  std::vector<int> search(int iterations, int tenure) {
    chart_.add("cut", 0, cut);
    chart_.add("best", 0, best);
    for (int iteration = 1; iteration <= iterations; iteration++) {
      t_.set("iteration", iteration);
      const int v = choose(iteration);
      if (v < 0) {
        t_.note("Every node is tabu: no move is allowed this time");
      } else {
        if (iteration <= tabu_until_[v]) {
          t_.note("Moving " + graph_.label(v) + " is tabu, but it beats the best cut so far: aspiration allows it");
        } else if (moves_.value(v, GAIN) < 0) {
          t_.note("No move improves the cut. Take the least bad one: move " + graph_.label(v));
        }
        flip(v, iteration, tenure);
        t_.set("cut", cut);
      }
      // Moves made `tenure` iterations ago stop being tabu.
      for (int u = 0; u < graph_.size(); u++) {
        if (tabu_until_[u] == iteration) {
          moves_.clear(u, TABU);
          moves_.mark(u, TABU, "idle");
        }
      }
      if (cut > best) {
        best = cut;
        best_side = side;
        t_.set("best", best);
      }
      chart_.add("cut", iteration, cut);
      chart_.add("best", iteration, best);
    }
    return best_side;
  }

 private:
  TracedGraph& graph_;
  TracedGrid& moves_;  // one row per node: what moving it would gain, and until when it may not move
  TracedPlot& chart_;
  Tracer& t_;

 public:
  std::vector<int> side;
  int cut = 0;
  int best = 0;
  std::vector<int> best_side;

 private:
  std::vector<int> tabu_until_;  // node v may not move again before iteration tabu_until_[v] + 1
};

void run(const Json& input, Tracer& t) {
  TracedGraph graph = t.graph("graph", input["graph"]);
  t.legend("visited", "Side 1");
  t.legend("target", "Side 2");
  t.legend("done", "In the cut");
  t.legend("rejected", "Tabu");
  const int n = graph.size();
  const std::vector<int> side = input["start"].as_int_vector();
  for (int v = 0; v < n; v++) graph.mark_node(v, SIDES[side[v]]);
  for (const Edge& e : graph.edges()) {
    if (side[e.u] != side[e.v]) graph.mark_edge(e.u, e.v, "done");
  }
  std::vector<std::string> labels;
  for (int v = 0; v < n; v++) labels.push_back(graph.label(v));
  TracedGrid moves = t.table("moves", labels, {"gain", "tabu until"});
  for (int v = 0; v < n; v++) moves.set(v, GAIN, gain_of(graph, side, v));
  TracedPlot chart = t.plot("cut weight", {"cut", "best"}, "iteration", "weight");
  TabuSearch search(graph, moves, chart, t, side);
  t.set("cut", search.cut);
  t.set("best", search.best);
  const std::vector<int> best_side =
      search.search(static_cast<int>(input["iterations"].as_int()), static_cast<int>(input["tenure"].as_int()));

  if (search.cut < search.best) {
    t.note("Return to the best cut seen");
    for (int v = 0; v < n; v++) {
      if (best_side[v] != search.side[v]) graph.mark_node(v, SIDES[best_side[v]]);
    }
    for (const Edge& e : graph.edges()) {
      const bool was_cut = best_side[e.u] != best_side[e.v];
      if (was_cut != (search.side[e.u] != search.side[e.v])) graph.mark_edge(e.u, e.v, was_cut ? "done" : "idle");
    }
  }
  t.set("cut", search.best);
}

ALGOVIZ_TOPIC("optimization/tabu-search", run);

}  // namespace
