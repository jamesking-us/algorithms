// Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
// worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
// the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
// and paging (least recently used against Belady's offline optimum).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// -- Ski rental ------------------------------------------------------------------------------------

// What renting at 1 a day and buying on the day the rent would reach the price costs over a season.
int break_even_cost(int days, int price) { return days < price ? days : price - 1 + price; }

void ski_rental(const Json& input, Tracer& t) {
  const int price = static_cast<int>(input["price"].as_int());
  const int days = static_cast<int>(input["days"].as_int());
  t.set("price", price);
  TracedPlot chart = t.plot("cost", {"rent, then buy", "best in hindsight"}, "day", "cost so far",
                            PlotOptions{.steps = {"rent, then buy", "best in hindsight"}});
  t.note("Skis cost " + std::to_string(price) +
         " to buy or 1 a day to rent, and nobody knows how long the season will last. "
         "Rent until the rent paid plus one more day would reach the price, then buy");
  int paid = 0;
  bool owned = false;
  for (int day = 1; day <= days; day++) {
    t.set("day", day);
    if (!owned) {
      if (paid + 1 < price) {
        paid += 1;
        t.set("decision", "rent");
      } else {
        paid += price;
        owned = true;
        t.set("decision", "buy");
        t.note("Day " + std::to_string(day) + ": " + std::to_string(day - 1) +
               " days of rent plus one more would reach the price, so buy");
      }
    }
    chart.add("rent, then buy", day, paid);
    chart.add("best in hindsight", day, std::min(day, price));
  }
  const int best = std::min(days, price);
  t.note("The season lasted " + std::to_string(days) + " days. Knowing that, the best choice costs " +
         std::to_string(best) + "; the rule paid " + std::to_string(paid) + ", " +
         decimal(static_cast<double>(paid) / best) + " times as much");
  // The same rule against every season the future might bring.
  TracedPlot ratios = t.plot("ratio", {"rent, then buy", "buy on day 1", "always rent"}, "season length (days)",
                             "cost / best in hindsight", PlotOptions{.log_y = true});
  ratios.reference("twice the best", 2);
  for (int length = 1; length <= 3 * price; length++) {
    const int hindsight = std::min(length, price);
    ratios.add("rent, then buy", length, static_cast<double>(break_even_cost(length, price)) / hindsight);
    ratios.add("buy on day 1", length, static_cast<double>(price) / hindsight);
    ratios.add("always rent", length, static_cast<double>(length) / hindsight);
  }
  t.note("Whatever the season, the rule pays at most " + decimal(static_cast<double>(2 * price - 1) / price) +
         " times the best: it is 2-competitive. Buying at once can pay " + std::to_string(price) +
         " times the best, and renting has no limit at all");
}

// -- The secretary problem ---------------------------------------------------------------------------

// Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
// Returns the position hired.
int hire(const std::vector<int>& scores, int skip) {
  int best_seen = 0;
  for (int i = 0; i < skip; i++) best_seen = std::max(best_seen, scores[i]);
  for (int i = skip; i < static_cast<int>(scores.size()); i++) {
    if (scores[i] > best_seen) return i;
  }
  return static_cast<int>(scores.size()) - 1;
}

void secretary(const Json& input, Tracer& t) {
  const int n = static_cast<int>(input["n"].as_int());
  const int trials = static_cast<int>(input["trials"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int skip = static_cast<int>(n * fmath::exp(-1.0));  // n / e, rounded down
  std::vector<int> order;  // scores: n is the best candidate
  for (int s = 1; s <= n; s++) order.push_back(s);
  prng.shuffle(order);
  TracedArray candidates = t.array("candidates", order);
  t.set("skip", skip);
  t.note(std::to_string(n) + " candidates arrive one at a time, and each must be hired or turned away on the spot. "
         "Watch the first " + std::to_string(skip) + " (n / e) without hiring, then hire the first who beats all of them");
  candidates.range("watched", 0, skip - 1);
  int best_seen = 0;
  int best_at = -1;
  for (int i = 0; i < skip; i++) {
    candidates.pointer("now", i);
    const int score = candidates.get(i);
    if (score > best_seen) {
      best_seen = score;
      best_at = i;
    }
  }
  candidates.pointer("now", -1);
  if (best_at >= 0) {
    candidates.mark(best_at, "pivot");
    t.set("best watched", best_seen);
  }
  int hired = n - 1;
  for (int i = skip; i < n; i++) {
    candidates.pointer("now", i);
    const int score = candidates.get(i);
    if (score > best_seen) {
      hired = i;
      break;
    }
    candidates.mark(i, "rejected");
  }
  candidates.pointer("now", -1);
  candidates.mark(hired, "target");
  const int top = static_cast<int>(std::find(order.begin(), order.end(), n) - order.begin());
  if (hired == top) {
    t.note("Hired the candidate at position " + std::to_string(hired + 1) + ", the best of all " + std::to_string(n));
  } else {
    candidates.mark(top, "path");
    t.note("Hired the candidate at position " + std::to_string(hired + 1) + ", scoring " + std::to_string(order[hired]) +
           "; the best, " + std::to_string(n) + ", was at position " + std::to_string(top + 1));
  }
  // Monte Carlo: how often each rule hires the very best, over many random orders.
  TracedPlot chart = t.plot("chance of hiring the best", {"observed"}, "candidates watched first", "fraction of trials",
                            PlotOptions{.y_min = 0, .y_max = 1});
  chart.reference("1/e", fmath::exp(-1.0));
  int best_wins = 0;
  int best_skip = 0;
  for (int watched = 0; watched < n; watched++) {
    int wins = 0;
    for (int trial = 0; trial < trials; trial++) {
      prng.shuffle(order);
      if (order[hire(order, watched)] == n) wins++;
    }
    chart.add("observed", watched, static_cast<double>(wins) / trials);
    if (wins > best_wins) {
      best_wins = wins;
      best_skip = watched;
    }
  }
  t.note("Over " + std::to_string(trials) + " random orders for each rule, watching " + std::to_string(best_skip) +
         " first did best, hiring the very best candidate in " + std::to_string(best_wins) + " of " +
         std::to_string(trials) + ". As n grows the best rule watches n / e and wins with probability 1/e, whatever the scores");
}

// -- Paging ----------------------------------------------------------------------------------------

// Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold.
std::string adversary_requests(int pages, int frames, int count) {
  std::vector<int> held;  // LRU order: least recently used first
  std::string requests;
  for (int k = 0; k < count; k++) {
    int page = -1;
    for (int p = 0; p < pages && page == -1; p++) {
      if (std::find(held.begin(), held.end(), p) == held.end()) page = p;
    }
    requests += static_cast<char>('A' + page);
    if (static_cast<int>(held.size()) == frames) held.erase(held.begin());
    held.push_back(page);
  }
  return requests;
}

// The next position after `now` at which the page is requested, or the length of the list if never.
int next_use(const std::string& requests, int now, const std::string& page) {
  for (int i = now + 1; i < static_cast<int>(requests.size()); i++) {
    if (requests[i] == page[0]) return i;
  }
  return static_cast<int>(requests.size());
}

// An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict.
int choose_victim(const std::vector<std::string>& held, const std::vector<int>& last_used, const std::string& requests,
                  int now, int policy) {
  for (int f = 0; f < static_cast<int>(held.size()); f++) {
    if (held[f].empty()) return f;
  }
  int victim = 0;
  for (int f = 1; f < static_cast<int>(held.size()); f++) {
    if (policy == 0) {
      if (last_used[f] < last_used[victim]) victim = f;
    } else if (next_use(requests, now, held[f]) > next_use(requests, now, held[victim])) {
      victim = f;
    }
  }
  return victim;
}

void paging(const Json& input, Tracer& t) {
  const int frames = static_cast<int>(input["frames"].as_int());
  const bool given = input.contains("requests");
  const std::string requests =
      given ? input["requests"].as_string()
            : adversary_requests(frames + 1, frames, static_cast<int>(input["adversary"].as_int()));
  TracedText text = t.text("requests", requests);
  std::vector<std::string> columns;
  for (int f = 0; f < frames; f++) columns.push_back("frame " + std::to_string(f + 1));
  TracedGrid table = t.table("frames", {"LRU", "Belady"}, columns);
  TracedPlot chart = t.plot("faults", {"LRU", "Belady"}, "request", "faults so far", PlotOptions{.steps = {"LRU", "Belady"}});
  std::vector<std::vector<std::string>> held(2, std::vector<std::string>(frames));  // the page in each frame, per policy
  std::vector<int> last_used(frames, 0);  // for LRU
  int faults[2] = {0, 0};
  int loaded[2] = {-1, -1};  // the frame each policy loaded last, to unmark it
  if (given) {
    t.note("LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, "
           "which only an offline policy can know");
  } else {
    t.note("The requests come from an adversary who watches LRU and always asks for the one page of " +
           std::to_string(frames + 1) + " it does not hold. Belady sees the whole list in advance");
  }
  for (int now = 0; now < static_cast<int>(requests.size()); now++) {
    text.pointer("now", now);
    const std::string page(1, text.get(now));
    for (int policy = 0; policy < 2; policy++) {
      int frame = -1;
      for (int f = 0; f < frames; f++) {
        if (held[policy][f] == page) frame = f;
      }
      if (frame == -1) {
        faults[policy]++;
        frame = choose_victim(held[policy], last_used, requests, now, policy);
        if (loaded[policy] >= 0) table.mark(policy, loaded[policy], "idle");
        held[policy][frame] = page;
        table.set_text(policy, frame, page);
        table.mark(policy, frame, "target");
        loaded[policy] = frame;
      }
      if (policy == 0) last_used[frame] = now + 1;
    }
    chart.add("LRU", now + 1, faults[0]);
    chart.add("Belady", now + 1, faults[1]);
  }
  text.pointer("now", -1);
  t.set("LRU faults", faults[0]);
  t.set("Belady faults", faults[1]);
  t.note("LRU faulted " + std::to_string(faults[0]) + " times and Belady " + std::to_string(faults[1]) + ". With " +
         std::to_string(frames) + " frames no online policy can promise better than " + std::to_string(frames) +
         " times Belady's count, and LRU keeps within that");
}

void run(const Json& input, Tracer& t) {
  const std::string& problem = input["problem"].as_string();
  if (problem == "ski rental") {
    ski_rental(input, t);
  } else if (problem == "secretary") {
    t.legend("pivot", "Best watched");
    t.legend("target", "Hired");
    t.legend("rejected", "Turned away");
    t.legend("path", "Best of all");
    secretary(input, t);
  } else {
    t.legend("target", "Just loaded");
    paging(input, t);
  }
}

ALGOVIZ_TOPIC("optimization/online-algorithms", run)

}  // namespace
