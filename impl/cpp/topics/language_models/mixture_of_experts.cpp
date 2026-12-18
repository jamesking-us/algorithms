// Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
// expert for every token. Each token is sent only to its two best experts, whose gate weights are
// renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
// a capacity limit sends the overflow to each token's next choice and evens the load.
//
// The gate scores are given in the input and the experts themselves are not run: the routing is the
// real mechanism, the numbers are made up.
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kTop = 2;  // experts per token

// The experts from highest gate score to lowest; equal scores keep their order.
std::vector<int> ranking(const std::vector<double>& scores) {
  std::vector<int> order;
  for (int e = 0; e < static_cast<int>(scores.size()); e++) {
    std::size_t at = order.size();
    while (at > 0 && scores[static_cast<std::size_t>(order[at - 1])] < scores[static_cast<std::size_t>(e)]) at--;
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(at), e);
  }
  return order;
}

// A softmax over the chosen experts only, in whole percent that add up to 100.
std::vector<int> weights_of(const std::vector<double>& scores, const std::vector<int>& chosen) {
  std::vector<int> percent;
  if (chosen.empty()) return percent;
  std::vector<double> raised;
  double total = 0.0;
  for (int e : chosen) {
    raised.push_back(fmath::exp(scores[static_cast<std::size_t>(e)] - scores[static_cast<std::size_t>(chosen[0])]));
    total += raised.back();
  }
  int sum = 0;
  for (double value : raised) {
    percent.push_back(static_cast<int>(std::floor(value / total * 100.0 + 0.5)));
    sum += percent.back();
  }
  percent[0] += 100 - sum;  // rounding may leave the sum one off: the best expert absorbs it
  return percent;
}

// Send each token, in order, to its best experts that still have room. Returns each token's experts.
std::vector<std::vector<int>> route(TracedGrid& gate, const std::vector<std::string>& names, int capacity,
                                    TracedGrid& weights, TracedArray& load, Tracer& t) {
  const int tokens = gate.rows();
  const int experts = gate.cols();
  std::vector<int> counts(static_cast<std::size_t>(experts), 0);
  std::vector<std::vector<int>> routes;
  int moved = 0;
  int dropped = 0;
  for (int i = 0; i < tokens; i++) {
    t.set("token", names[static_cast<std::size_t>(i)]);
    std::vector<double> scores;
    for (int e = 0; e < experts; e++) scores.push_back(gate.real_value(i, e));
    std::vector<int> chosen;
    bool overflowed = false;
    for (int e : ranking(scores)) {
      if (static_cast<int>(chosen.size()) == kTop) break;
      if (capacity > 0 && counts[static_cast<std::size_t>(e)] == capacity) {
        gate.mark(i, e, "rejected");  // this expert is full: fall through to the next choice
        overflowed = true;
        continue;
      }
      chosen.push_back(e);
      gate.mark(i, e, overflowed ? "frontier" : "done");
      counts[static_cast<std::size_t>(e)]++;
      load.set(e, counts[static_cast<std::size_t>(e)]);
    }
    if (overflowed) {
      moved++;
      t.set("tokens moved to a later choice", moved);
    }
    if (static_cast<int>(chosen.size()) < kTop) {
      dropped += kTop - static_cast<int>(chosen.size());
      t.set("places left unfilled", dropped);
    }
    const std::vector<int> percent = weights_of(scores, chosen);
    for (std::size_t k = 0; k < chosen.size(); k++) weights.set(i, chosen[k], percent[k]);
    routes.push_back(chosen);
  }
  return routes;
}

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "One of the token's two best experts");
  t.legend("rejected", "Expert full");
  t.legend("frontier", "A later choice, taken after an overflow");
  t.legend("pivot", "Busiest expert");
  TracedGrid gate = t.grid("gate scores", input["gate"]);
  const std::vector<std::string> tokens = strings(input["gate"]["row_labels"]);
  const std::vector<std::string> experts = strings(input["gate"]["col_labels"]);
  const int count = static_cast<int>(experts.size());
  TracedGrid weights = t.table("weights in percent", tokens, experts);
  TracedArray load = t.array("tokens per expert", std::vector<int>(experts.size(), 0));
  const int capacity = static_cast<int>(input["capacity"].as_int());
  if (capacity > 0) t.set("capacity per expert", capacity);
  const std::vector<std::vector<int>> routes = route(gate, tokens, capacity, weights, load, t);
  int busiest = 0;
  for (int e = 0; e < count; e++) {
    if (load.peek(e) > load.peek(busiest)) busiest = e;
  }
  int slots = 0;
  for (const std::vector<int>& chosen : routes) slots += static_cast<int>(chosen.size());
  if (load.peek(busiest) * count > slots) load.mark(busiest, "pivot");
  std::string even = std::to_string(slots / count);
  if (slots % count != 0) even += " or " + std::to_string(slots / count + 1);
  t.note(experts[static_cast<std::size_t>(busiest)] + " handles " + std::to_string(load.peek(busiest)) + " of the " +
         std::to_string(slots) + " token-expert pairs; an even split would give each expert " + even);
}

ALGOVIZ_TOPIC("language-models/mixture-of-experts", run)

}  // namespace
