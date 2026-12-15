// Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
// per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
// question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
// part of that doubling delay (jitter), which is what stops clients that failed together from returning
// together.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// How many steps a client waits after its `rejections`-th rejection in a row.
int wait_steps(const std::string& strategy, int rejections, int base, int limit, Prng& prng) {
  if (strategy == "immediate") return 1;
  if (strategy == "fixed") return base;
  int window = base;  // base, 2 * base, 4 * base, ... but never more than `limit`
  for (int k = 0; k < rejections - 1; k++) {
    if (window >= limit) break;
    window *= 2;
  }
  if (window > limit) window = limit;
  if (strategy == "exponential") return window;
  return 1 + prng.next_int(window);  // full jitter: anywhere in the window, chosen at random
}

// Run `steps` time steps. Client c makes its first call at step arrivals[c]; in each step the service
// serves the first `capacity` callers, lowest client number first. Return the step at which each client
// was served (-1 if it never was) and the number of rejected calls.
std::pair<std::vector<int>, int> simulate(const std::vector<int>& arrivals, int capacity, int steps,
                                          const std::string& strategy, int base, int limit, Prng& prng,
                                          TracedGrid& timeline, TracedPlot& chart, Tracer& t) {
  const int clients = static_cast<int>(arrivals.size());
  std::vector<int> next_call = arrivals;
  std::vector<int> rejections(arrivals.size(), 0);
  std::vector<int> served_at(arrivals.size(), -1);
  int wasted = 0;
  for (int step = 0; step < steps; step++) {
    int calls = 0;
    for (int client = 0; client < clients; client++) {
      const std::size_t c = static_cast<std::size_t>(client);
      if (served_at[c] >= 0 || next_call[c] != step) continue;
      calls++;
      timeline.set(client, step, rejections[c] + 1);  // which attempt this is
      if (calls <= capacity) {
        served_at[c] = step;
        timeline.mark(client, step, "done");
      } else {
        wasted++;
        rejections[c]++;
        next_call[c] = step + wait_steps(strategy, rejections[c], base, limit, prng);
        timeline.mark(client, step, "rejected");
      }
    }
    chart.add("calls", step, calls);
    if (calls > capacity) t.set("rejected calls", wasted);
  }
  return {served_at, wasted};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Served");
  t.legend("rejected", "Rejected");
  const std::vector<int> arrivals = input["arrivals"].as_int_vector();
  const int steps = static_cast<int>(input["steps"].as_int());
  const int capacity = static_cast<int>(input["capacity"].as_int());
  const int clients = static_cast<int>(arrivals.size());
  std::vector<std::string> rows;
  std::vector<std::string> columns;
  for (int c = 0; c < clients; c++) rows.push_back("client " + std::to_string(c + 1));
  for (int s = 0; s < steps; s++) columns.push_back(std::to_string(s));
  TracedGrid timeline = t.table("calls", rows, columns);
  TracedPlot chart = t.plot("load", {"calls", "capacity"}, "step", "calls in the step");
  chart.add("capacity", 0, capacity);  // a level line to compare the load against
  chart.add("capacity", steps - 1, capacity);
  t.set("rejected calls", 0);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const auto [served_at, wasted] =
      simulate(arrivals, capacity, steps, input["strategy"].as_string(), static_cast<int>(input["base"].as_int()),
               static_cast<int>(input["limit"].as_int()), prng, timeline, chart, t);
  int served = 0;
  int last = 0;
  for (int step : served_at) {
    if (step >= 0) {
      served++;
      if (step > last) last = step;
    }
  }
  if (served == clients) {
    t.note("All " + std::to_string(served) + " clients were served by step " + std::to_string(last) +
           ", at the price of " + std::to_string(wasted) + " rejected calls");
  } else {
    t.note("After " + std::to_string(steps) + " steps " + std::to_string(served) + " of " + std::to_string(clients) +
           " clients have been served, at the price of " + std::to_string(wasted) + " rejected calls");
  }
}

ALGOVIZ_TOPIC("agents/retry-with-backoff", run)

}  // namespace
