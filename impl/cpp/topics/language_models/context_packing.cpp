// Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
// prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
// or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
// wrong; the third is always right and costs a table.
//
// The chunks, their token counts and their scores are made up: no retriever or model runs here.
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The columns of the chunks table.
constexpr int kTokens = 0, kScore = 1, kPer100 = 2, kByScore = 3, kByDensity = 4, kOptimal = 5;
constexpr int kUsed = 0, kTotal = 1;  // the columns of the results table

struct Chunk {
  int tokens = 0;
  int score = 0;
};

// Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division.
bool better(const Chunk& a, const Chunk& b, bool by_density) {
  if (by_density) return a.score * b.tokens > b.score * a.tokens;
  return a.score > b.score;
}

// The chunks from best to worst: by score, or by score per token. Equal ones stay in input order.
std::vector<int> ranked(const std::vector<Chunk>& chunks, bool by_density) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(chunks.size()); i++) {
    std::size_t at = order.size();
    while (at > 0 && better(chunks[static_cast<std::size_t>(i)], chunks[static_cast<std::size_t>(order[at - 1])], by_density)) {
      at--;
    }
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(at), i);
  }
  return order;
}

// Go down the ranking and take every chunk that still fits.
std::vector<int> greedy(const std::vector<Chunk>& chunks, int budget, bool by_density, int column, TracedGrid& table,
                        Tracer& t) {
  std::vector<int> chosen;
  int left = budget;
  for (int i : ranked(chunks, by_density)) {
    t.set("budget left", left);
    if (table.get(i, kTokens) <= left) {
      left -= chunks[static_cast<std::size_t>(i)].tokens;
      chosen.push_back(i);
      table.set_text(i, column, "in");
      table.mark(i, column, "done");
    } else {
      table.set_text(i, column, "out");
      table.mark(i, column, "rejected");
    }
  }
  t.set("budget left", left);
  return chosen;
}

// The largest number of tokens that divides every cost and the budget: the table needs one column per unit.
int unit_of(const std::vector<Chunk>& chunks, int budget) {
  int unit = budget;
  for (const Chunk& chunk : chunks) {
    int a = unit;
    int b = chunk.tokens;
    while (b != 0) {
      const int rest = a % b;
      a = b;
      b = rest;
    }
    unit = a;
  }
  return unit;
}

// The best set exactly. best[c] is the highest score reachable with c units of budget and the
// chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score.
std::vector<int> optimal(const std::vector<Chunk>& chunks, int budget, int unit, TracedArray& best, TracedGrid& table) {
  const int capacity = budget / unit;
  const int n = static_cast<int>(chunks.size());
  std::vector<std::vector<bool>> took(chunks.size(), std::vector<bool>(static_cast<std::size_t>(capacity + 1), false));
  for (int i = 0; i < n; i++) {
    const Chunk& chunk = chunks[static_cast<std::size_t>(i)];
    const int cost = chunk.tokens / unit;
    table.mark(i, kTokens, "active");
    for (int c = capacity; c >= cost; c--) {  // downwards, so that a chunk is not used twice
      const int with_chunk = best.peek(c - cost) + chunk.score;
      if (with_chunk > best.peek(c)) {
        best.set(c, with_chunk);
        took[static_cast<std::size_t>(i)][static_cast<std::size_t>(c)] = true;
      }
    }
    table.mark(i, kTokens, "idle");
  }

  // Walk back from the full budget to read off which chunks the best score used.
  std::vector<int> chosen;
  int c = capacity;
  for (int i = n - 1; i >= 0; i--) {
    if (took[static_cast<std::size_t>(i)][static_cast<std::size_t>(c)]) {
      chosen.push_back(i);
      c -= chunks[static_cast<std::size_t>(i)].tokens / unit;
      table.set_text(i, kOptimal, "in");
      table.mark(i, kOptimal, "done");
    } else {
      table.set_text(i, kOptimal, "out");
      table.mark(i, kOptimal, "rejected");
    }
  }
  std::reverse(chosen.begin(), chosen.end());
  return chosen;
}

// Write a policy's tokens used and total score into the results table. Returns the score.
int report(TracedGrid& results, int row, const std::vector<Chunk>& chunks, const std::vector<int>& chosen) {
  int used = 0;
  int score = 0;
  for (int i : chosen) {
    used += chunks[static_cast<std::size_t>(i)].tokens;
    score += chunks[static_cast<std::size_t>(i)].score;
  }
  results.set(row, kUsed, used);
  results.set(row, kTotal, score);
  return score;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "In the prompt");
  t.legend("rejected", "Left out");
  t.legend("target", "The best score possible");
  t.legend("frontier", "Below the best");
  std::vector<std::string> names;
  std::vector<Chunk> chunks;
  for (const Json& chunk : input["chunks"].as_array()) {
    names.push_back(chunk[0].as_string());
    chunks.push_back({static_cast<int>(chunk[1].as_int()), static_cast<int>(chunk[2].as_int())});
  }
  const int budget = static_cast<int>(input["budget"].as_int());
  const int n = static_cast<int>(chunks.size());
  TracedGrid table = t.table("chunks", names, {"tokens", "score", "per 100", "by score", "by density", "optimal"});
  for (int i = 0; i < n; i++) {
    const Chunk& chunk = chunks[static_cast<std::size_t>(i)];
    table.set(i, kTokens, chunk.tokens);
    table.set(i, kScore, chunk.score);
    table.set(i, kPer100, chunk.score * 100 / chunk.tokens);
  }
  TracedGrid results = t.table("results", {"greedy by score", "greedy by density", "optimal"}, {"tokens used", "score"});
  t.set("budget", budget);

  const int by_score = report(results, 0, chunks, greedy(chunks, budget, false, kByScore, table, t));
  const int by_density = report(results, 1, chunks, greedy(chunks, budget, true, kByDensity, table, t));
  t.set("budget left", nullptr);

  const int unit = unit_of(chunks, budget);
  TracedArray best = t.array("best score by budget", std::vector<int>(static_cast<std::size_t>(budget / unit + 1), 0));
  t.note("The exact answer: one bar per " + std::to_string(unit) + " tokens of budget, raised chunk by chunk");
  const int best_score = report(results, 2, chunks, optimal(chunks, budget, unit, best, table));

  results.mark(0, kTotal, by_score == best_score ? "target" : "frontier");
  results.mark(1, kTotal, by_density == best_score ? "target" : "frontier");
  results.mark(2, kTotal, "target");
  std::vector<std::string> missed;
  if (by_score < best_score) missed.push_back("by score");
  if (by_density < best_score) missed.push_back("by density");
  if (missed.empty()) {
    t.note("Both greedy rules find the best score, " + std::to_string(best_score));
  } else {
    std::string who = missed[0];
    for (std::size_t i = 1; i < missed.size(); i++) who += " and greedy " + missed[i];
    t.note("The best score is " + std::to_string(best_score) + ". Greedy " + who + " missed it");
  }
}

ALGOVIZ_TOPIC("language-models/context-packing", run)

}  // namespace
