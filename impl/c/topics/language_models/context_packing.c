// Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
// prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
// or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
// wrong; the third is always right and costs a table.
//
// The chunks, their token counts and their scores are made up: no retriever or model runs here.
#include "algoviz/topic.h"

// The columns of the chunks table.
enum { TOKENS = 0, SCORE = 1, PER100 = 2, BY_SCORE = 3, BY_DENSITY = 4, OPTIMAL = 5 };
enum { USED = 0, TOTAL = 1 };  // the columns of the results table

typedef struct {
  int tokens;
  int score;
} Chunk;

// Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division.
static bool better(const Chunk *a, const Chunk *b, bool by_density) {
  if (by_density) return a->score * b->tokens > b->score * a->tokens;
  return a->score > b->score;
}

// The chunks from best to worst: by score, or by score per token. Equal ones stay in input order.
static AvInts ranked(const Chunk *chunks, int n, bool by_density) {
  AvInts order = {0};
  for (int i = 0; i < n; i++) {
    int at = order.len;
    while (at > 0 && better(&chunks[i], &chunks[order.items[at - 1]], by_density)) {
      at--;
    }
    av_insert(&order, at, i);
  }
  return order;
}

// Go down the ranking and take every chunk that still fits.
static AvInts greedy(const Chunk *chunks, int n, int budget, bool by_density, int column, AvGrid *table, AvTracer *t) {
  AvInts chosen = {0};
  int left = budget;
  const AvInts order = ranked(chunks, n, by_density);
  for (int k = 0; k < order.len; k++) {
    const int i = order.items[k];
    av_set(t, "budget left", av_int(left));
    if (av_grid_get(table, i, TOKENS) <= left) {
      left -= chunks[i].tokens;
      av_push(&chosen, i);
      av_grid_set_text(table, i, column, "in");
      av_grid_mark(table, i, column, "done");
    } else {
      av_grid_set_text(table, i, column, "out");
      av_grid_mark(table, i, column, "rejected");
    }
  }
  av_set(t, "budget left", av_int(left));
  return chosen;
}

// The largest number of tokens that divides every cost and the budget: the table needs one column per unit.
static int unit_of(const Chunk *chunks, int n, int budget) {
  int unit = budget;
  for (int i = 0; i < n; i++) {
    int a = unit;
    int b = chunks[i].tokens;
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
static AvInts optimal(const Chunk *chunks, int n, int budget, int unit, AvArray *best, AvGrid *table) {
  const int capacity = budget / unit;
  bool **took = AV_NEW(bool *, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) took[i] = AV_NEW(bool, capacity + 1);
  for (int i = 0; i < n; i++) {
    const Chunk *chunk = &chunks[i];
    const int cost = chunk->tokens / unit;
    av_grid_mark(table, i, TOKENS, "active");
    for (int c = capacity; c >= cost; c--) {  // downwards, so that a chunk is not used twice
      const int with_chunk = av_array_peek(best, c - cost) + chunk->score;
      if (with_chunk > av_array_peek(best, c)) {
        av_array_set(best, c, with_chunk);
        took[i][c] = true;
      }
    }
    av_grid_mark(table, i, TOKENS, "idle");
  }

  // Walk back from the full budget to read off which chunks the best score used.
  AvInts chosen = {0};
  int c = capacity;
  for (int i = n - 1; i >= 0; i--) {
    if (took[i][c]) {
      av_push(&chosen, i);
      c -= chunks[i].tokens / unit;
      av_grid_set_text(table, i, OPTIMAL, "in");
      av_grid_mark(table, i, OPTIMAL, "done");
    } else {
      av_grid_set_text(table, i, OPTIMAL, "out");
      av_grid_mark(table, i, OPTIMAL, "rejected");
    }
  }
  for (int lo = 0, hi = chosen.len - 1; lo < hi; lo++, hi--) {
    const int swap = chosen.items[lo];
    chosen.items[lo] = chosen.items[hi];
    chosen.items[hi] = swap;
  }
  return chosen;
}

// Write a policy's tokens used and total score into the results table. Returns the score.
static int report(AvGrid *results, int row, const Chunk *chunks, const AvInts *chosen) {
  int used = 0;
  int score = 0;
  for (int k = 0; k < chosen->len; k++) {
    const int i = chosen->items[k];
    used += chunks[i].tokens;
    score += chunks[i].score;
  }
  av_grid_set(results, row, USED, used);
  av_grid_set(results, row, TOTAL, score);
  return score;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "In the prompt");
  av_legend(t, "rejected", "Left out");
  av_legend(t, "target", "The best score possible");
  av_legend(t, "frontier", "Below the best");
  const AvJson *items = av_get(input, "chunks");
  const int n = av_len(items);
  const char **names = AV_NEW(const char *, n > 0 ? n : 1);
  Chunk *chunks = AV_NEW(Chunk, n > 0 ? n : 1);
  for (int i = 0; i < n; i++) {
    const AvJson *chunk = av_at(items, i);
    names[i] = av_at_str(chunk, 0);
    chunks[i] = (Chunk){(int)av_at_int(chunk, 1), (int)av_at_int(chunk, 2)};
  }
  const int budget = (int)av_get_int(input, "budget");
  static const char *const CHUNK_COLUMNS[] = {"tokens", "score", "per 100", "by score", "by density", "optimal"};
  AvGrid *table = av_table(t, "chunks", names, n, CHUNK_COLUMNS, 6);
  for (int i = 0; i < n; i++) {
    const Chunk *chunk = &chunks[i];
    av_grid_set(table, i, TOKENS, chunk->tokens);
    av_grid_set(table, i, SCORE, chunk->score);
    av_grid_set(table, i, PER100, chunk->score * 100 / chunk->tokens);
  }
  static const char *const RESULT_ROWS[] = {"greedy by score", "greedy by density", "optimal"};
  static const char *const RESULT_COLUMNS[] = {"tokens used", "score"};
  AvGrid *results = av_table(t, "results", RESULT_ROWS, 3, RESULT_COLUMNS, 2);
  av_set(t, "budget", av_int(budget));

  const AvInts score_choice = greedy(chunks, n, budget, false, BY_SCORE, table, t);
  const int by_score = report(results, 0, chunks, &score_choice);
  const AvInts density_choice = greedy(chunks, n, budget, true, BY_DENSITY, table, t);
  const int by_density = report(results, 1, chunks, &density_choice);
  av_set(t, "budget left", av_null());

  const int unit = unit_of(chunks, n, budget);
  const int bars = budget / unit + 1;
  int *zeros = AV_NEW(int, bars);
  AvArray *best = av_array(t, "best score by budget", zeros, bars);
  av_notef(t, "The exact answer: one bar per %d tokens of budget, raised chunk by chunk", unit);
  const AvInts optimal_choice = optimal(chunks, n, budget, unit, best, table);
  const int best_score = report(results, 2, chunks, &optimal_choice);

  av_grid_mark(results, 0, TOTAL, by_score == best_score ? "target" : "frontier");
  av_grid_mark(results, 1, TOTAL, by_density == best_score ? "target" : "frontier");
  av_grid_mark(results, 2, TOTAL, "target");
  AvStrs missed = {0};
  if (by_score < best_score) av_push(&missed, "by score");
  if (by_density < best_score) av_push(&missed, "by density");
  if (missed.len == 0) {
    av_notef(t, "Both greedy rules find the best score, %d", best_score);
  } else {
    const char *who = missed.items[0];
    for (int i = 1; i < missed.len; i++) who = av_format("%s and greedy %s", who, missed.items[i]);
    av_notef(t, "The best score is %d. Greedy %s missed it", best_score, who);
  }
}

ALGOVIZ_TOPIC("language-models/context-packing", run);
