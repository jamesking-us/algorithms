// Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
// every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
// Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Serve requests[k] requests at tick k, starting with a full bucket. Return how many were
// accepted at each tick.
std::vector<int> limit(int capacity, int rate, const std::vector<int>& requests, Tracer& t) {
  TracedArray bucket = t.array("bucket", std::vector<int>(static_cast<std::size_t>(capacity), 1));  // one slot per token the bucket can hold
  std::vector<std::string> columns;
  for (std::size_t k = 0; k < requests.size(); k++) columns.push_back(std::to_string(k));
  TracedGrid ticks = t.table("ticks", {"requests", "accepted", "dropped", "tokens"}, columns);
  TracedPlot chart = t.plot("over time", {"tokens", "requests", "accepted"}, "tick", "count");
  int tokens = capacity;
  std::vector<int> accepted_at;
  bool warned = false;  // the first drop gets a note
  for (int now = 0; now < static_cast<int>(requests.size()); now++) {
    // Refill: `rate` tokens a tick, but never more than the bucket holds.
    int added = 0;
    while (added < rate && tokens < capacity) {
      bucket.set(tokens, 1);
      tokens++;
      added++;
    }

    int arriving = requests[static_cast<std::size_t>(now)];
    ticks.set(0, now, arriving);
    int accepted = 0;
    for (int k = 0; k < arriving; k++) {
      if (tokens > 0) {
        tokens--;  // the request spends a token and goes through
        bucket.extent(tokens, capacity);
        accepted++;
      }
    }
    int dropped = arriving - accepted;
    if (dropped > 0 && !warned) {
      t.note("The bucket ran dry at tick " + std::to_string(now) + ": " + std::to_string(dropped) + " of " +
             std::to_string(arriving) + " requests are dropped");
      warned = true;
    }
    ticks.set(1, now, accepted);
    ticks.set(2, now, dropped);
    ticks.set(3, now, tokens);
    if (accepted > 0) ticks.mark(1, now, "target");
    if (dropped > 0) ticks.mark(2, now, "rejected");
    chart.add("tokens", now, tokens);
    chart.add("requests", now, arriving);
    chart.add("accepted", now, accepted);
    accepted_at.push_back(accepted);
  }
  int total = 0;
  int asked = 0;
  for (int accepted : accepted_at) total += accepted;
  for (int arriving : requests) asked += arriving;
  t.set("accepted", total);
  t.set("dropped", asked - total);
  return accepted_at;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Accepted");
  t.legend("rejected", "Dropped");
  limit(static_cast<int>(input["capacity"].as_int()), static_cast<int>(input["rate"].as_int()),
        input["requests"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("systems/token-bucket", run)

}  // namespace
