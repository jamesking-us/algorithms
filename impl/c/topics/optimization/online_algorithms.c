// Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
// worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
// the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
// and paging (least recently used against Belady's offline optimum).
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

static int min_int(int a, int b) { return b < a ? b : a; }

// -- Ski rental ------------------------------------------------------------------------------------

// What renting at 1 a day and buying on the day the rent would reach the price costs over a season.
static int break_even_cost(int days, int price) { return days < price ? days : price - 1 + price; }

static void ski_rental(const AvJson *input, AvTracer *t) {
  const int price = (int)av_get_int(input, "price");
  const int days = (int)av_get_int(input, "days");
  av_set(t, "price", av_int(price));
  const char *series[] = {"rent, then buy", "best in hindsight"};
  AvPlot *chart = av_plot_with(t, "cost", series, 2, "day", "cost so far",
                               ((AvPlotOptions){.steps = series, .step_count = 2}));
  av_notef(t,
           "Skis cost %d to buy or 1 a day to rent, and nobody knows how long the season will last. "
           "Rent until the rent paid plus one more day would reach the price, then buy",
           price);
  int paid = 0;
  bool owned = false;
  for (int day = 1; day <= days; day++) {
    av_set(t, "day", av_int(day));
    if (!owned) {
      if (paid + 1 < price) {
        paid += 1;
        av_set(t, "decision", av_str("rent"));
      } else {
        paid += price;
        owned = true;
        av_set(t, "decision", av_str("buy"));
        av_notef(t, "Day %d: %d days of rent plus one more would reach the price, so buy", day, day - 1);
      }
    }
    av_plot_add(chart, "rent, then buy", day, paid);
    av_plot_add(chart, "best in hindsight", day, min_int(day, price));
  }
  const int best = min_int(days, price);
  av_notef(t, "The season lasted %d days. Knowing that, the best choice costs %d; the rule paid %d, %s times as much",
           days, best, paid, decimal((double)paid / best));
  // The same rule against every season the future might bring.
  const char *rules[] = {"rent, then buy", "buy on day 1", "always rent"};
  AvPlot *ratios = av_plot_with(t, "ratio", rules, 3, "season length (days)", "cost / best in hindsight",
                                ((AvPlotOptions){.log_y = true}));
  av_plot_reference(ratios, "twice the best", 2);
  for (int length = 1; length <= 3 * price; length++) {
    const int hindsight = min_int(length, price);
    av_plot_add(ratios, "rent, then buy", length, (double)break_even_cost(length, price) / hindsight);
    av_plot_add(ratios, "buy on day 1", length, (double)price / hindsight);
    av_plot_add(ratios, "always rent", length, (double)length / hindsight);
  }
  av_notef(t,
           "Whatever the season, the rule pays at most %s times the best: it is 2-competitive. Buying at once can pay "
           "%d times the best, and renting has no limit at all",
           decimal((double)(2 * price - 1) / price), price);
}

// -- The secretary problem ---------------------------------------------------------------------------

// Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
// Returns the position hired.
static int hire(const int *scores, int n, int skip) {
  int best_seen = 0;
  for (int i = 0; i < skip; i++) best_seen = best_seen < scores[i] ? scores[i] : best_seen;
  for (int i = skip; i < n; i++) {
    if (scores[i] > best_seen) return i;
  }
  return n - 1;
}

static void secretary(const AvJson *input, AvTracer *t) {
  const int n = (int)av_get_int(input, "n");
  const int trials = (int)av_get_int(input, "trials");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int skip = (int)(n * av_exp(-1.0));  // n / e, rounded down
  int *order = AV_NEW(int, n);               // scores: n is the best candidate
  for (int s = 1; s <= n; s++) order[s - 1] = s;
  av_prng_shuffle(&prng, order, n);
  AvArray *candidates = av_array(t, "candidates", order, n);
  av_set(t, "skip", av_int(skip));
  av_notef(t,
           "%d candidates arrive one at a time, and each must be hired or turned away on the spot. "
           "Watch the first %d (n / e) without hiring, then hire the first who beats all of them",
           n, skip);
  av_array_range(candidates, "watched", 0, skip - 1);
  int best_seen = 0;
  int best_at = -1;
  for (int i = 0; i < skip; i++) {
    av_array_pointer(candidates, "now", i);
    const int score = av_array_get(candidates, i);
    if (score > best_seen) {
      best_seen = score;
      best_at = i;
    }
  }
  av_array_pointer(candidates, "now", -1);
  if (best_at >= 0) {
    av_array_mark(candidates, best_at, "pivot");
    av_set(t, "best watched", av_int(best_seen));
  }
  int hired = n - 1;
  for (int i = skip; i < n; i++) {
    av_array_pointer(candidates, "now", i);
    const int score = av_array_get(candidates, i);
    if (score > best_seen) {
      hired = i;
      break;
    }
    av_array_mark(candidates, i, "rejected");
  }
  av_array_pointer(candidates, "now", -1);
  av_array_mark(candidates, hired, "target");
  int top = n;
  for (int i = 0; i < n; i++) {
    if (order[i] == n) {
      top = i;
      break;
    }
  }
  if (hired == top) {
    av_notef(t, "Hired the candidate at position %d, the best of all %d", hired + 1, n);
  } else {
    av_array_mark(candidates, top, "path");
    av_notef(t, "Hired the candidate at position %d, scoring %d; the best, %d, was at position %d", hired + 1,
             order[hired], n, top + 1);
  }
  // Monte Carlo: how often each rule hires the very best, over many random orders.
  const char *series[] = {"observed"};
  AvPlot *chart = av_plot_with(t, "chance of hiring the best", series, 1, "candidates watched first",
                               "fraction of trials", ((AvPlotOptions){.y_min = 0, .y_max = 1}));
  av_plot_reference(chart, "1/e", av_exp(-1.0));
  int best_wins = 0;
  int best_skip = 0;
  for (int watched = 0; watched < n; watched++) {
    int wins = 0;
    for (int trial = 0; trial < trials; trial++) {
      av_prng_shuffle(&prng, order, n);
      if (order[hire(order, n, watched)] == n) wins++;
    }
    av_plot_add(chart, "observed", watched, (double)wins / trials);
    if (wins > best_wins) {
      best_wins = wins;
      best_skip = watched;
    }
  }
  av_notef(t,
           "Over %d random orders for each rule, watching %d first did best, hiring the very best candidate in %d of "
           "%d. As n grows the best rule watches n / e and wins with probability 1/e, whatever the scores",
           trials, best_skip, best_wins, trials);
}

// -- Paging ----------------------------------------------------------------------------------------

// Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold.
static const char *adversary_requests(int pages, int frames, int count) {
  AvInts held = {0};  // LRU order: least recently used first
  char *requests = AV_NEW(char, count + 1);
  for (int k = 0; k < count; k++) {
    int page = -1;
    for (int p = 0; p < pages && page == -1; p++) {
      if (!av_ints_contains(&held, p)) page = p;
    }
    requests[k] = (char)('A' + page);
    if (held.len == frames) av_remove(&held, 0);
    av_push(&held, page);
  }
  return requests;
}

// The next position after `now` at which the page is requested, or the length of the list if never.
static int next_use(const char *requests, int now, char page) {
  const int n = (int)strlen(requests);
  for (int i = now + 1; i < n; i++) {
    if (requests[i] == page) return i;
  }
  return n;
}

// An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict.
static int choose_victim(const char *held, int frames, const int *last_used, const char *requests, int now,
                         int policy) {
  for (int f = 0; f < frames; f++) {
    if (held[f] == '\0') return f;
  }
  int victim = 0;
  for (int f = 1; f < frames; f++) {
    if (policy == 0) {
      if (last_used[f] < last_used[victim]) victim = f;
    } else if (next_use(requests, now, held[f]) > next_use(requests, now, held[victim])) {
      victim = f;
    }
  }
  return victim;
}

static void paging(const AvJson *input, AvTracer *t) {
  const int frames = (int)av_get_int(input, "frames");
  const bool given = av_has(input, "requests");
  const char *requests = given ? av_get_str(input, "requests")
                               : adversary_requests(frames + 1, frames, (int)av_get_int(input, "adversary"));
  AvText *text = av_text(t, "requests", requests);
  const char **columns = AV_NEW(const char *, frames);
  for (int f = 0; f < frames; f++) columns[f] = av_format("frame %d", f + 1);
  const char *rows[] = {"LRU", "Belady"};
  AvGrid *table = av_table(t, "frames", rows, 2, columns, frames);
  AvPlot *chart = av_plot_with(t, "faults", rows, 2, "request", "faults so far",
                               ((AvPlotOptions){.steps = rows, .step_count = 2}));
  char *held[2] = {AV_NEW(char, frames), AV_NEW(char, frames)};  // the page in each frame, per policy
  int *last_used = AV_NEW(int, frames);                          // for LRU
  int faults[2] = {0, 0};
  int loaded[2] = {-1, -1};  // the frame each policy loaded last, to unmark it
  if (given) {
    av_note(t,
            "LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, "
            "which only an offline policy can know");
  } else {
    av_notef(t,
             "The requests come from an adversary who watches LRU and always asks for the one page of %d it does not "
             "hold. Belady sees the whole list in advance",
             frames + 1);
  }
  const int count = (int)strlen(requests);
  for (int now = 0; now < count; now++) {
    av_text_pointer(text, "now", now);
    const char page = av_text_get(text, now);
    for (int policy = 0; policy < 2; policy++) {
      int frame = -1;
      for (int f = 0; f < frames; f++) {
        if (held[policy][f] == page) frame = f;
      }
      if (frame == -1) {
        faults[policy]++;
        frame = choose_victim(held[policy], frames, last_used, requests, now, policy);
        if (loaded[policy] >= 0) av_grid_mark(table, policy, loaded[policy], "idle");
        held[policy][frame] = page;
        av_grid_set_text(table, policy, frame, av_format("%c", page));
        av_grid_mark(table, policy, frame, "target");
        loaded[policy] = frame;
      }
      if (policy == 0) last_used[frame] = now + 1;
    }
    av_plot_add(chart, "LRU", now + 1, faults[0]);
    av_plot_add(chart, "Belady", now + 1, faults[1]);
  }
  av_text_pointer(text, "now", -1);
  av_set(t, "LRU faults", av_int(faults[0]));
  av_set(t, "Belady faults", av_int(faults[1]));
  av_notef(t,
           "LRU faulted %d times and Belady %d. With %d frames no online policy can promise better than %d times "
           "Belady's count, and LRU keeps within that",
           faults[0], faults[1], frames, frames);
}

static void run(const AvJson *input, AvTracer *t) {
  const char *problem = av_get_str(input, "problem");
  if (strcmp(problem, "ski rental") == 0) {
    ski_rental(input, t);
  } else if (strcmp(problem, "secretary") == 0) {
    av_legend(t, "pivot", "Best watched");
    av_legend(t, "target", "Hired");
    av_legend(t, "rejected", "Turned away");
    av_legend(t, "path", "Best of all");
    secretary(input, t);
  } else {
    av_legend(t, "target", "Just loaded");
    paging(input, t);
  }
}

ALGOVIZ_TOPIC("optimization/online-algorithms", run);
