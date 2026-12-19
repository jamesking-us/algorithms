// Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
// every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
// Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.
#include "algoviz/topic.h"

// Serve requests[k] requests at tick k, starting with a full bucket. Return how many were
// accepted at each tick.
static int *limit(int capacity, int rate, const int *requests, int n, AvTracer *t) {
  int *full = AV_NEW(int, capacity);
  for (int k = 0; k < capacity; k++) full[k] = 1;
  AvArray *bucket = av_array(t, "bucket", full, capacity);  // one slot per token the bucket can hold
  const char **columns = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) columns[k] = av_format("%d", k);
  const char *rows[] = {"requests", "accepted", "dropped", "tokens"};
  AvGrid *ticks = av_table(t, "ticks", rows, 4, columns, n);
  const char *series[] = {"tokens", "requests", "accepted"};
  AvPlot *chart = av_plot(t, "over time", series, 3, "tick", "count");
  int tokens = capacity;
  int *accepted_at = AV_NEW(int, n);
  bool warned = false;  // the first drop gets a note
  for (int now = 0; now < n; now++) {
    // Refill: `rate` tokens a tick, but never more than the bucket holds.
    int added = 0;
    while (added < rate && tokens < capacity) {
      av_array_set(bucket, tokens, 1);
      tokens++;
      added++;
    }

    const int arriving = requests[now];
    av_grid_set(ticks, 0, now, arriving);
    int accepted = 0;
    for (int k = 0; k < arriving; k++) {
      if (tokens > 0) {
        tokens--;  // the request spends a token and goes through
        av_array_extent(bucket, tokens, capacity);
        accepted++;
      }
    }
    const int dropped = arriving - accepted;
    if (dropped > 0 && !warned) {
      av_notef(t, "The bucket ran dry at tick %d: %d of %d requests are dropped", now, dropped, arriving);
      warned = true;
    }
    av_grid_set(ticks, 1, now, accepted);
    av_grid_set(ticks, 2, now, dropped);
    av_grid_set(ticks, 3, now, tokens);
    if (accepted > 0) av_grid_mark(ticks, 1, now, "target");
    if (dropped > 0) av_grid_mark(ticks, 2, now, "rejected");
    av_plot_add(chart, "tokens", now, tokens);
    av_plot_add(chart, "requests", now, arriving);
    av_plot_add(chart, "accepted", now, accepted);
    accepted_at[now] = accepted;
  }
  int total = 0;
  int asked = 0;
  for (int k = 0; k < n; k++) total += accepted_at[k];
  for (int k = 0; k < n; k++) asked += requests[k];
  av_set(t, "accepted", av_int(total));
  av_set(t, "dropped", av_int(asked - total));
  return accepted_at;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Accepted");
  av_legend(t, "rejected", "Dropped");
  const AvJson *requests = av_get(input, "requests");
  limit((int)av_get_int(input, "capacity"), (int)av_get_int(input, "rate"), av_as_ints(requests), av_len(requests), t);
}

ALGOVIZ_TOPIC("systems/token-bucket", run);
