// Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
// if no answer has come after a short delay send a second copy and take whichever answers first. The
// slow tail of the latency distribution all but disappears, for a few percent more requests when the
// delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
// the shared Prng, and a slow period makes every copy slow.
#include "algoviz/topic.h"

enum { DETAILED = 10 };  // requests drawn on the timeline
// The percentiles on the chart.
static const int CHARTED[] = {50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100};
enum { CHARTED_COUNT = 19 };
enum { P50 = 0, P95 = 1, P99 = 2, COPIES = 3 };  // the columns of the summary table
enum { NO_HEDGE = -1 };

// A stand-in for one call to the service: how long it takes to answer, in milliseconds. Most calls are
// fast; `slow_percent` of them, and all of them during a slow period, are slow.
static int service_latency(const AvJson *spec, bool slow_period, AvPrng *prng) {
  const bool slow = av_prng_next_int(prng, 100) < (int)av_get_int(spec, "slow_percent");
  if (slow || slow_period) {
    const int from = (int)av_get_int(spec, "slow_from");
    return from + av_prng_next_int(prng, (int)av_get_int(spec, "slow_to") - from + 1);
  }
  const int from = (int)av_get_int(spec, "fast_from");
  return from + av_prng_next_int(prng, (int)av_get_int(spec, "fast_to") - from + 1);
}

static int compare_ints(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return (x > y) - (x < y);
}

// The p-th percentile by nearest rank: the smallest value with at least p percent of the values at or
// below it.
static int percentile(const AvInts *values, int p) {
  AvInts ordered = av_ints_copy(values);
  av_sort(ordered.items, ordered.len, sizeof(int), compare_ints);
  int rank = (p * ordered.len + 99) / 100;
  if (rank < 1) {
    rank = 1;
  }
  return ordered.items[rank - 1];
}

// When the answer arrives if a second copy goes out `delay` after the first, unless the first has
// answered by then.
static int hedged(int first, int second, int delay) {
  if (delay == NO_HEDGE || first <= delay) {
    return first;
  }
  return delay + second < first ? delay + second : first;
}

static double min_real(double a, double b) { return b < a ? b : a; }

// Draw up to DETAILED requests from `start` on, one to a row: each copy as a line from when it is sent
// to when it would answer, and a diamond where the answer that is used arrives.
static void draw_timeline(AvPlane *plane, const AvInts *first, const AvInts *second, int delay, int start,
                          AvTracer *t) {
  const double right = av_plane_x_max(plane);
  int count = first->len - start;
  if (DETAILED < count) {
    count = DETAILED;
  }
  if (delay > 0) {
    const double xy[] = {(double)delay, 0.4, (double)delay, DETAILED + 0.6};
    av_plane_path(plane, "hedge delay", xy, 2, false, "pivot");
  }
  bool explained = false;
  for (int k = 0; k < count; k++) {
    const int i = start + k;
    const int one = first->items[i];
    const int two = second->items[i];
    const double y = (double)(DETAILED - k);
    const double line[] = {0.0, y, min_real((double)one, right), y};
    av_plane_path(plane, av_format("request %d", i + 1), line, 2, false, "active");
    const int answer = hedged(one, two, delay);
    if (delay != NO_HEDGE && one > delay) {
      const double copy[] = {(double)delay, y - 0.35, min_real((double)(delay + two), right), y - 0.35};
      av_plane_path(plane, av_format("second copy of request %d", i + 1), copy, 2, false, "frontier");
    }
    const bool won_by_second = answer < one;
    const int point = av_plane_add_labelled(plane, min_real((double)answer, right), won_by_second ? y - 0.35 : y,
                                            av_format("%d ms", answer), "diamond");
    av_plane_mark(plane, point, "done");
    if (won_by_second && !explained && delay > 0) {
      explained = true;
      av_notef(t,
               "Request %d: no answer after %d ms, so a second copy goes out. It answers at %d ms; the first copy "
               "would have taken %d ms",
               i + 1, delay, answer, one);
    }
  }
}

// Draw the latency at each charted percentile, without hedging and with it.
static void draw_percentiles(AvPlot *chart, const AvInts *plain, const AvInts *raced, bool hedging) {
  for (int k = 0; k < CHARTED_COUNT; k++) {
    const int p = CHARTED[k];
    av_plot_add(chart, "without hedging", p, (double)percentile(plain, p));
    if (hedging) {
      av_plot_add(chart, "with hedging", p, (double)percentile(raced, p));
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "First copy");
  av_legend(t, "frontier", "Second copy");
  av_legend(t, "done", "The answer that is used");
  av_legend(t, "pivot", "Hedge delay");
  const int n = (int)av_get_int(input, "requests");
  const int slow_from = (int)av_get_int(input, "slow_period_from");
  const int slow_to = (int)av_get_int(input, "slow_period_to");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  AvInts first = {0};
  AvInts second = {0};
  for (int i = 0; i < n; i++) {
    const bool slow_period = slow_from <= i && i < slow_to;
    const int one = service_latency(av_get(input, "service"), slow_period, &prng);
    av_push(&first, one);
    const int two = service_latency(av_get(input, "service"), slow_period, &prng);
    av_push(&second, two);
  }

  // When to send the second copy: a fixed delay, or a percentile of what one copy takes.
  int delay = (int)av_get_int(input, "hedge_delay");
  const int hedge_percentile = (int)av_get_int(input, "hedge_percentile");
  if (hedge_percentile > 0) {
    delay = percentile(&first, hedge_percentile);
    av_set(t, "hedge delay (ms)", av_int(delay));
    av_notef(t, "%d%% of single requests answer within %d ms: wait that long before sending a second copy",
             hedge_percentile, delay);
  } else if (delay != NO_HEDGE) {
    av_set(t, "hedge delay (ms)", av_int(delay));
  }
  AvInts raced = {0};
  for (int i = 0; i < first.len; i++) {
    av_push(&raced, hedged(first.items[i], second.items[i], delay));
  }

  AvPlane *plane = av_plane(t, "timeline", av_get(input, "plane"));
  draw_timeline(plane, &first, &second, delay, (int)av_get_int(input, "detail_from"), t);

  av_set(t, "requests", av_int(n));
  const bool hedging = delay != NO_HEDGE;
  const char *rows[] = {"without hedging", "with hedging"};
  const int nrows = hedging ? 2 : 1;
  AvPlot *chart = av_plot(t, "latency by percentile", rows, nrows, "percentile", "milliseconds");
  av_notef(t,
           "The chart reads percentiles off all %d requests: the point above 95 is the time within which 95%% of "
           "them were answered. The slow tail is the climb at the right-hand end",
           n);
  draw_percentiles(chart, &first, &raced, hedging);

  const char *columns[] = {"p50", "p95", "p99", "copies sent"};
  AvGrid *summary = av_table(t, "summary", rows, nrows, columns, 4);
  av_grid_set(summary, 0, P50, percentile(&first, 50));
  av_grid_set(summary, 0, P95, percentile(&first, 95));
  av_grid_set(summary, 0, P99, percentile(&first, 99));
  av_grid_set(summary, 0, COPIES, n);
  if (delay == NO_HEDGE) {
    av_notef(t,
             "Half the requests answer within %d ms, but one in a hundred takes %d ms or more: the tail, not the "
             "median, is what a user of many calls feels",
             percentile(&first, 50), percentile(&first, 99));
    return;
  }
  int extra = 0;
  int wasted = 0;  // second copies sent during the slow period
  for (int i = 0; i < n; i++) {
    if (first.items[i] > delay) {
      extra++;
      if (slow_from <= i && i < slow_to) {
        wasted++;
      }
    }
  }
  av_grid_set(summary, 1, P50, percentile(&raced, 50));
  av_grid_set(summary, 1, P95, percentile(&raced, 95));
  av_grid_set(summary, 1, P99, percentile(&raced, 99));
  av_grid_set(summary, 1, COPIES, n + extra);
  av_set(t, "extra load", av_str(av_format("%d%%", (200 * extra + n) / (2 * n))));
  const int before = percentile(&first, 50);
  const int after = percentile(&raced, 50);
  const char *median = after == before ? av_format("stays at %d ms", after)
                                       : av_format("goes from %d ms to %d ms", before, after);
  av_notef(t, "%d second copies for %d requests. The 99th percentile goes from %d ms to %d ms and the median %s", extra,
           n, percentile(&first, 99), percentile(&raced, 99), median);
  if (wasted > 0) {
    av_notef(t,
             "%d of the second copies went out during the slow period, when a second copy is as slow as the first: "
             "they bought almost nothing and added load to a service already in trouble",
             wasted);
  }
}

ALGOVIZ_TOPIC("agents/hedged-requests", run);
