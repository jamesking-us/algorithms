// Binary search on the answer: the smallest ship capacity that delivers every package in time.
#include <algorithm>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Load packages in order, starting a new day whenever the next one would not fit.
// Return whether that takes at most `days` days. Every package must weigh at most `capacity`.
bool ships_in_time(TracedArray& weights, Tracer& t, int capacity, int days) {
  t.enter("ships_in_time", {{"capacity", capacity}});
  int day = 1;
  int load = 0;
  int first = 0;
  t.set("day", day);
  for (int i = 0; i < weights.size(); i++) {
    int weight = weights.get(i);
    if (load + weight > capacity) {  // does not fit: it goes on the next day
      day++;
      load = 0;
      first = i;
      t.set("day", day);
      if (day > days) {
        weights.range("day", 1, 0);
        t.exit();
        return false;
      }
    }
    load += weight;
    weights.range("day", first, i);
  }
  weights.range("day", 1, 0);
  t.exit();
  return true;
}

// Return the smallest capacity that ships every package, in order, within `days` days.
int least_capacity(TracedArray& weights, Tracer& t, int days) {
  t.set("days", days);
  int lo = 0;
  int hi = 0;
  for (int i = 0; i < weights.size(); i++) {
    int weight = weights.peek(i);
    lo = std::max(lo, weight);  // a ship must carry the heaviest package
    hi += weight;               // carrying everything at once always works
  }
  t.set("lo", lo);
  t.set("hi", hi);
  while (lo < hi) {
    int capacity = lo + (hi - lo) / 2;
    if (ships_in_time(weights, t, capacity, days)) {
      hi = capacity;  // works: the answer is this or smaller
      t.set("hi", hi);
    } else {
      lo = capacity + 1;  // too small: so is everything below it
      t.set("lo", lo);
    }
  }
  t.set("day", Json());
  t.set("answer", lo);
  return lo;
}

void run(const Json& input, Tracer& t) {
  TracedArray weights = t.array("weights", input["weights"]);
  least_capacity(weights, t, static_cast<int>(input["days"].as_int()));
}

ALGOVIZ_TOPIC("searching/binary-search-the-answer", run)

}  // namespace
