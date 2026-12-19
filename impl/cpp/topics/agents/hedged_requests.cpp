// Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
// if no answer has come after a short delay send a second copy and take whichever answers first. The
// slow tail of the latency distribution all but disappears, for a few percent more requests when the
// delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
// the shared Prng, and a slow period makes every copy slow.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int DETAILED = 10;                            // requests drawn on the timeline
// The percentiles on the chart.
const std::vector<int> CHARTED = {50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100};
const int P50 = 0, P95 = 1, P99 = 2, COPIES = 3;    // the columns of the summary table
const int NO_HEDGE = -1;

// A stand-in for one call to the service: how long it takes to answer, in milliseconds. Most calls are
// fast; `slow_percent` of them, and all of them during a slow period, are slow.
int service_latency(const Json& spec, bool slow_period, Prng& prng) {
  const bool slow = prng.next_int(100) < static_cast<int>(spec["slow_percent"].as_int());
  if (slow || slow_period) {
    const int from = static_cast<int>(spec["slow_from"].as_int());
    return from + prng.next_int(static_cast<int>(spec["slow_to"].as_int()) - from + 1);
  }
  const int from = static_cast<int>(spec["fast_from"].as_int());
  return from + prng.next_int(static_cast<int>(spec["fast_to"].as_int()) - from + 1);
}

// The p-th percentile by nearest rank: the smallest value with at least p percent of the values at or
// below it.
int percentile(const std::vector<int>& values, int p) {
  std::vector<int> ordered = values;
  std::sort(ordered.begin(), ordered.end());
  const int rank = (p * static_cast<int>(ordered.size()) + 99) / 100;
  return ordered[static_cast<std::size_t>(std::max(rank, 1) - 1)];
}

// When the answer arrives if a second copy goes out `delay` after the first, unless the first has
// answered by then.
int hedged(int first, int second, int delay) {
  if (delay == NO_HEDGE || first <= delay) return first;
  return std::min(first, delay + second);
}

// Draw up to DETAILED requests from `start` on, one to a row: each copy as a line from when it is sent
// to when it would answer, and a diamond where the answer that is used arrives.
void draw_timeline(TracedPlane& plane, const std::vector<int>& first, const std::vector<int>& second, int delay,
                   int start, Tracer& t) {
  const double right = plane.x_max();
  const int count = std::min(DETAILED, static_cast<int>(first.size()) - start);
  if (delay > 0) {
    plane.path("hedge delay", {{static_cast<double>(delay), 0.4}, {static_cast<double>(delay), DETAILED + 0.6}}, false,
               "pivot");
  }
  bool explained = false;
  for (int k = 0; k < count; k++) {
    const int i = start + k;
    const int one = first[static_cast<std::size_t>(i)];
    const int two = second[static_cast<std::size_t>(i)];
    const double y = static_cast<double>(DETAILED - k);
    plane.path("request " + std::to_string(i + 1), {{0.0, y}, {std::min(static_cast<double>(one), right), y}}, false,
               "active");
    const int answer = hedged(one, two, delay);
    if (delay != NO_HEDGE && one > delay) {
      plane.path("second copy of request " + std::to_string(i + 1),
                 {{static_cast<double>(delay), y - 0.35}, {std::min(static_cast<double>(delay + two), right), y - 0.35}},
                 false, "frontier");
    }
    const bool won_by_second = answer < one;
    const int point = plane.add(std::min(static_cast<double>(answer), right), won_by_second ? y - 0.35 : y,
                                std::to_string(answer) + " ms", "diamond");
    plane.mark(point, "done");
    if (won_by_second && !explained && delay > 0) {
      explained = true;
      t.note("Request " + std::to_string(i + 1) + ": no answer after " + std::to_string(delay) +
             " ms, so a second copy goes out. It answers at " + std::to_string(answer) +
             " ms; the first copy would have taken " + std::to_string(one) + " ms");
    }
  }
}

// Draw the latency at each charted percentile, without hedging and with it.
void draw_percentiles(TracedPlot& chart, const std::vector<int>& plain, const std::vector<int>& raced, bool hedging) {
  for (const int p : CHARTED) {
    chart.add("without hedging", p, static_cast<double>(percentile(plain, p)));
    if (hedging) chart.add("with hedging", p, static_cast<double>(percentile(raced, p)));
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "First copy");
  t.legend("frontier", "Second copy");
  t.legend("done", "The answer that is used");
  t.legend("pivot", "Hedge delay");
  const int n = static_cast<int>(input["requests"].as_int());
  const int slow_from = static_cast<int>(input["slow_period_from"].as_int());
  const int slow_to = static_cast<int>(input["slow_period_to"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<int> first;
  std::vector<int> second;
  for (int i = 0; i < n; i++) {
    const bool slow_period = slow_from <= i && i < slow_to;
    first.push_back(service_latency(input["service"], slow_period, prng));
    second.push_back(service_latency(input["service"], slow_period, prng));
  }

  // When to send the second copy: a fixed delay, or a percentile of what one copy takes.
  int delay = static_cast<int>(input["hedge_delay"].as_int());
  const int hedge_percentile = static_cast<int>(input["hedge_percentile"].as_int());
  if (hedge_percentile > 0) {
    delay = percentile(first, hedge_percentile);
    t.set("hedge delay (ms)", delay);
    t.note(std::to_string(hedge_percentile) + "% of single requests answer within " + std::to_string(delay) +
           " ms: wait that long before sending a second copy");
  } else if (delay != NO_HEDGE) {
    t.set("hedge delay (ms)", delay);
  }
  std::vector<int> raced;
  for (std::size_t i = 0; i < first.size(); i++) raced.push_back(hedged(first[i], second[i], delay));

  TracedPlane plane = t.plane("timeline", input["plane"]);
  draw_timeline(plane, first, second, delay, static_cast<int>(input["detail_from"].as_int()), t);

  t.set("requests", n);
  const bool hedging = delay != NO_HEDGE;
  const std::vector<std::string> rows = hedging ? std::vector<std::string>{"without hedging", "with hedging"}
                                                : std::vector<std::string>{"without hedging"};
  TracedPlot chart = t.plot("latency by percentile", rows, "percentile", "milliseconds");
  t.note("The chart reads percentiles off all " + std::to_string(n) +
         " requests: the point above 95 is the time within which 95% of them were answered. The slow tail is the "
         "climb at the right-hand end");
  draw_percentiles(chart, first, raced, hedging);

  TracedGrid summary = t.table("summary", rows, {"p50", "p95", "p99", "copies sent"});
  summary.set(0, P50, percentile(first, 50));
  summary.set(0, P95, percentile(first, 95));
  summary.set(0, P99, percentile(first, 99));
  summary.set(0, COPIES, n);
  if (delay == NO_HEDGE) {
    t.note("Half the requests answer within " + std::to_string(percentile(first, 50)) +
           " ms, but one in a hundred takes " + std::to_string(percentile(first, 99)) +
           " ms or more: the tail, not the median, is what a user of many calls feels");
    return;
  }
  int extra = 0;
  int wasted = 0;  // second copies sent during the slow period
  for (int i = 0; i < n; i++) {
    if (first[static_cast<std::size_t>(i)] > delay) {
      extra++;
      if (slow_from <= i && i < slow_to) wasted++;
    }
  }
  summary.set(1, P50, percentile(raced, 50));
  summary.set(1, P95, percentile(raced, 95));
  summary.set(1, P99, percentile(raced, 99));
  summary.set(1, COPIES, n + extra);
  t.set("extra load", std::to_string((200 * extra + n) / (2 * n)) + "%");
  const int before = percentile(first, 50);
  const int after = percentile(raced, 50);
  const std::string median = after == before
                                 ? "stays at " + std::to_string(after) + " ms"
                                 : "goes from " + std::to_string(before) + " ms to " + std::to_string(after) + " ms";
  t.note(std::to_string(extra) + " second copies for " + std::to_string(n) +
         " requests. The 99th percentile goes from " + std::to_string(percentile(first, 99)) + " ms to " +
         std::to_string(percentile(raced, 99)) + " ms and the median " + median);
  if (wasted > 0) {
    t.note(std::to_string(wasted) +
           " of the second copies went out during the slow period, when a second copy is as slow as the first: they "
           "bought almost nothing and added load to a service already in trouble");
  }
}

ALGOVIZ_TOPIC("agents/hedged-requests", run)

}  // namespace
