// Binary search on the answer: the smallest ship capacity that delivers every package in time.
#include "algoviz/topic.h"

// Load packages in order, starting a new day whenever the next one would not fit.
// Return whether that takes at most `days` days. Every package must weigh at most `capacity`.
static bool ships_in_time(AvArray *weights, AvTracer *t, int capacity, int days) {
  av_enter_with(t, "ships_in_time", {"capacity", av_int(capacity)});
  int day = 1;
  int load = 0;
  int first = 0;
  av_set(t, "day", av_int(day));
  for (int i = 0; i < av_array_size(weights); i++) {
    int weight = av_array_get(weights, i);
    if (load + weight > capacity) {  // does not fit: it goes on the next day
      day++;
      load = 0;
      first = i;
      av_set(t, "day", av_int(day));
      if (day > days) {
        av_array_range(weights, "day", 1, 0);
        av_exit(t);
        return false;
      }
    }
    load += weight;
    av_array_range(weights, "day", first, i);
  }
  av_array_range(weights, "day", 1, 0);
  av_exit(t);
  return true;
}

// Return the smallest capacity that ships every package, in order, within `days` days.
static int least_capacity(AvArray *weights, AvTracer *t, int days) {
  av_set(t, "days", av_int(days));
  int lo = 0;
  int hi = 0;
  for (int i = 0; i < av_array_size(weights); i++) {
    int weight = av_array_peek(weights, i);
    if (weight > lo) lo = weight;  // a ship must carry the heaviest package
    hi += weight;                  // carrying everything at once always works
  }
  av_set(t, "lo", av_int(lo));
  av_set(t, "hi", av_int(hi));
  while (lo < hi) {
    int capacity = lo + (hi - lo) / 2;
    if (ships_in_time(weights, t, capacity, days)) {
      hi = capacity;  // works: the answer is this or smaller
      av_set(t, "hi", av_int(hi));
    } else {
      lo = capacity + 1;  // too small: so is everything below it
      av_set(t, "lo", av_int(lo));
    }
  }
  av_set(t, "day", av_null());
  av_set(t, "answer", av_int(lo));
  return lo;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *weights = av_array_json(t, "weights", av_get(input, "weights"));
  least_capacity(weights, t, (int)av_get_int(input, "days"));
}

ALGOVIZ_TOPIC("searching/binary-search-the-answer", run);
