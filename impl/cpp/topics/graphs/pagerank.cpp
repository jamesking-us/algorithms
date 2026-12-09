// PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle.
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kDamping = 0.85;     // the share of a page's rank that follows its links; the rest is spread over all pages
constexpr double kTolerance = 0.001;  // stop when a round changes the ranks by less than this in total
constexpr int kMaxRounds = 100;

// Return the rank of every page. The ranks are positive and add up to 1.
std::vector<double> pagerank(TracedGraph& g, Tracer& t) {
  int n = g.size();
  std::vector<std::vector<int>> links(n);  // the pages each page links to
  for (const Edge& edge : g.edges()) {
    links[edge.u].push_back(edge.v);
  }
  for (int u = 0; u < n; u++) {
    if (links[u].empty()) {
      t.note(g.label(u) + " links to nothing. Its rank is shared among all pages, as if it linked to every one");
    }
  }

  std::vector<double> rank(n, 1.0 / n);
  for (int u = 0; u < n; u++) {
    g.set_value(u, rank[u]);
  }
  TracedPlot chart = t.plot("change", {"total change"}, "round", "total change");
  t.set("tolerance", kTolerance);
  int rounds = 0;
  double change = 1.0;
  while (change >= kTolerance && rounds < kMaxRounds) {
    rounds++;
    t.set("round", rounds);
    double stranded = 0.0;  // rank held by pages with no links
    for (int u = 0; u < n; u++) {
      if (links[u].empty()) {
        stranded += rank[u];
      }
    }
    // Every page starts the round with the same small amount, whoever links to it.
    double share = (1.0 - kDamping) / n + kDamping * stranded / n;
    std::vector<double> new_rank(n, share);
    for (int u = 0; u < n; u++) {
      if (!links[u].empty()) {
        double gift = kDamping * rank[u] / static_cast<double>(links[u].size());
        for (int v : links[u]) {
          if (rounds == 1) {
            g.inspect(u, v);
          }
          new_rank[v] += gift;
        }
      }
    }

    change = 0.0;
    for (int u = 0; u < n; u++) {
      change += std::fabs(new_rank[u] - rank[u]);
      rank[u] = new_rank[u];
      g.set_value(u, rank[u]);
    }
    chart.add("total change", rounds, change);
  }

  if (change < kTolerance) {
    t.note("The last round moved less than the tolerance in total: the ranks have settled after " +
           std::to_string(rounds) + " rounds");
  }
  return rank;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  pagerank(g, t);
}

ALGOVIZ_TOPIC("graphs/pagerank", run)

}  // namespace
