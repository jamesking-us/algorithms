// Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
//
// proposer_ranks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
// receiver_ranks[r][p] how receiver r ranks proposer p. Both are tables on screen.
class Matchmaking {
 public:
  Matchmaking(TracedGraph& g, Tracer& t, TracedGrid& proposer_ranks, TracedGrid& receiver_ranks)
      : g_(g),
        t_(t),
        n_(g.size() / 2),
        proposer_ranks_(proposer_ranks),
        receiver_ranks_(receiver_ranks),
        choices_(n_, std::vector<int>(n_, 0)),
        next_choice_(n_, 0),
        partner_(g.size(), -1) {
    // Each proposer's receivers, favourite first, read off their row of the table.
    for (int p = 0; p < n_; ++p) {
      for (int r = 0; r < n_; ++r) {
        choices_[p][proposer_ranks.value(p, r) - 1] = r;
      }
    }
  }

  // Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals.
  std::pair<std::vector<int>, int> run() {
    TracedQueue free = t_.queue("free", "g");
    for (int p = 0; p < n_; ++p) {
      free.push(p);
    }
    int proposals = 0;
    while (!free.empty()) {
      int p = free.pop();
      int r = choices_[p][next_choice_[p]];  // the best receiver p has not yet proposed to
      ++next_choice_[p];
      int receiver = n_ + r;
      int rank = proposer_ranks_.get(p, r);
      g_.inspect(p, receiver);
      ++proposals;
      t_.set("proposals", proposals);
      int offer = receiver_ranks_.get(r, p);
      int current = partner_[receiver];
      if (current == -1) {
        engage(p, r, rank, offer);
        continue;
      }
      int held = receiver_ranks_.get(r, current);
      if (offer < held) {
        // The receiver trades up; the proposer left behind is free again and will try their next choice.
        partner_[current] = -1;
        g_.mark_edge(current, receiver, "rejected");
        proposer_ranks_.mark(current, r, "rejected");
        g_.mark_node(current, "idle");
        g_.clear_value(current);
        free.push(current);
        engage(p, r, rank, offer);
      } else {
        g_.mark_edge(p, receiver, "rejected");
        proposer_ranks_.mark(p, r, "rejected");
        free.push(p);
      }
    }
    return {finish(), proposals};
  }

 private:
  // Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner.
  void engage(int p, int r, int rank, int offer) {
    int receiver = n_ + r;
    partner_[p] = receiver;
    partner_[receiver] = p;
    g_.mark_edge(p, receiver, "frontier");
    g_.mark_node(p, "visited");
    g_.mark_node(receiver, "visited");
    g_.set_value(p, rank);
    g_.set_value(receiver, offer);
  }

  // Make the engagements final, and add up how each side ranks its partners.
  std::vector<int> finish() {
    int proposer_total = 0;
    int receiver_total = 0;
    std::vector<int> matched;
    for (int p = 0; p < n_; ++p) {
      int r = partner_[p] - n_;
      matched.push_back(r);
      g_.mark_edge(p, n_ + r, "path");
      proposer_ranks_.mark(p, r, "done");
      receiver_ranks_.mark(r, p, "done");
      g_.mark_node(p, "done");
      g_.mark_node(n_ + r, "done");
      proposer_total += proposer_ranks_.value(p, r);
      receiver_total += receiver_ranks_.value(r, p);
    }
    t_.set("proposers' ranks added up", proposer_total);
    t_.set("receivers' ranks added up", receiver_total);
    return matched;
  }

  TracedGraph& g_;
  Tracer& t_;
  int n_;
  TracedGrid& proposer_ranks_;
  TracedGrid& receiver_ranks_;
  std::vector<std::vector<int>> choices_;
  std::vector<int> next_choice_;  // how far down their list each proposer has gone
  std::vector<int> partner_;  // the node each node is engaged to, or -1
};

// Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals.
std::pair<std::vector<int>, int> stable_matching(TracedGraph& g, Tracer& t, TracedGrid& proposer_ranks,
                                                 TracedGrid& receiver_ranks) {
  return Matchmaking(g, t, proposer_ranks, receiver_ranks).run();
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  TracedGrid proposer_ranks = t.grid("proposer ranks", input["proposer_ranks"]);
  TracedGrid receiver_ranks = t.grid("receiver ranks", input["receiver_ranks"]);
  stable_matching(g, t, proposer_ranks, receiver_ranks);
}

ALGOVIZ_TOPIC("graphs/stable-matching", run)

}  // namespace
