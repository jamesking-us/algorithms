// Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
// per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
// question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
// part of that doubling delay (jitter), which is what stops clients that failed together from returning
// together.
#include "algoviz/topic.h"

// How many steps a client waits after its `rejections`-th rejection in a row.
static int wait_steps(const char *strategy, int rejections, int base, int limit, AvPrng *prng) {
  if (strcmp(strategy, "immediate") == 0) return 1;
  if (strcmp(strategy, "fixed") == 0) return base;
  int window = base;  // base, 2 * base, 4 * base, ... but never more than `limit`
  for (int k = 0; k < rejections - 1; k++) {
    if (window >= limit) break;
    window *= 2;
  }
  if (window > limit) window = limit;
  if (strcmp(strategy, "exponential") == 0) return window;
  return 1 + av_prng_next_int(prng, window);  // full jitter: anywhere in the window, chosen at random
}

// Run `steps` time steps. Client c makes its first call at step arrivals[c]; in each step the service
// serves the first `capacity` callers, lowest client number first. Return the step at which each client
// was served (-1 if it never was), and the number of rejected calls in *wasted_calls.
static int *simulate(const int *arrivals, int clients, int capacity, int steps, const char *strategy, int base,
                     int limit, AvPrng *prng, AvGrid *timeline, AvPlot *chart, AvTracer *t, int *wasted_calls) {
  int *next_call = AV_NEW(int, clients);
  for (int c = 0; c < clients; c++) next_call[c] = arrivals[c];
  int *rejections = AV_NEW(int, clients);
  int *served_at = AV_NEW(int, clients);
  for (int c = 0; c < clients; c++) served_at[c] = -1;
  int wasted = 0;
  for (int step = 0; step < steps; step++) {
    int calls = 0;
    for (int client = 0; client < clients; client++) {
      if (served_at[client] >= 0 || next_call[client] != step) continue;
      calls++;
      av_grid_set(timeline, client, step, rejections[client] + 1);  // which attempt this is
      if (calls <= capacity) {
        served_at[client] = step;
        av_grid_mark(timeline, client, step, "done");
      } else {
        wasted++;
        rejections[client]++;
        next_call[client] = step + wait_steps(strategy, rejections[client], base, limit, prng);
        av_grid_mark(timeline, client, step, "rejected");
      }
    }
    av_plot_add(chart, "calls", step, calls);
    if (calls > capacity) av_set(t, "rejected calls", av_int(wasted));
  }
  *wasted_calls = wasted;
  return served_at;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Served");
  av_legend(t, "rejected", "Rejected");
  const int *arrivals = av_as_ints(av_get(input, "arrivals"));
  const int steps = (int)av_get_int(input, "steps");
  const int capacity = (int)av_get_int(input, "capacity");
  const int clients = av_len(av_get(input, "arrivals"));
  const char **rows = AV_NEW(const char *, clients);
  const char **columns = AV_NEW(const char *, steps);
  for (int c = 0; c < clients; c++) rows[c] = av_format("client %d", c + 1);
  for (int s = 0; s < steps; s++) columns[s] = av_format("%d", s);
  AvGrid *timeline = av_table(t, "calls", rows, clients, columns, steps);
  static const char *const series[] = {"calls", "capacity"};
  AvPlot *chart = av_plot(t, "load", series, 2, "step", "calls in the step");
  av_plot_add(chart, "capacity", 0, capacity);  // a level line to compare the load against
  av_plot_add(chart, "capacity", steps - 1, capacity);
  av_set(t, "rejected calls", av_int(0));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  int wasted = 0;
  const int *served_at = simulate(arrivals, clients, capacity, steps, av_get_str(input, "strategy"),
                                  (int)av_get_int(input, "base"), (int)av_get_int(input, "limit"), &prng, timeline,
                                  chart, t, &wasted);
  int served = 0;
  int last = 0;
  for (int c = 0; c < clients; c++) {
    const int step = served_at[c];
    if (step >= 0) {
      served++;
      if (step > last) last = step;
    }
  }
  if (served == clients) {
    av_notef(t, "All %d clients were served by step %d, at the price of %d rejected calls", served, last, wasted);
  } else {
    av_notef(t, "After %d steps %d of %d clients have been served, at the price of %d rejected calls", steps, served,
             clients, wasted);
  }
}

ALGOVIZ_TOPIC("agents/retry-with-backoff", run);
