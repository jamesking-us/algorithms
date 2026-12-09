// Coin change: the fewest coins that add up to an amount, built up from smaller amounts.
#include <optional>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return a shortest list of coins that add up to amount, or nothing if no list does.
std::optional<std::vector<int>> coin_change(TracedArray& coins, int amount, Tracer& t) {
  const int impossible = amount + 1;  // every coin is worth at least 1, so no real answer uses this many
  std::vector<int> unknown(amount + 1, impossible);
  unknown[0] = 0;
  TracedArray dp = t.array("dp", unknown);  // dp[a]: the fewest coins that make a
  TracedArray used = t.array("used", std::vector<int>(amount + 1, 0));  // used[a]: the coin added last to make a

  for (int a = 1; a <= amount; a++) {
    dp.pointer("amount", a);
    int best = impossible;
    int best_coin = 0;
    for (int k = 0; k < coins.size(); k++) {
      int coin = coins.get(k);
      if (coin <= a) {
        int candidate = dp.get(a - coin) + 1;  // make a - coin, then add this coin
        if (candidate < best) {
          best = candidate;
          best_coin = coin;
        }
      }
    }
    if (best < impossible) {
      dp.set(a, best);
      used.set(a, best_coin);
    } else {
      dp.mark(a, "rejected");
    }
  }

  int fewest = dp.get(amount);
  if (fewest == impossible) {
    t.note("No combination of these coins makes the amount");
    return std::nullopt;
  }
  t.set("fewest coins", fewest);

  // Walk back: each step removes the coin that was added last.
  std::vector<int> chosen;
  int remaining = amount;
  while (remaining > 0) {
    int coin = used.get(remaining);
    used.mark(remaining, "path");
    chosen.push_back(coin);
    remaining -= coin;
  }
  return chosen;
}

void run(const Json& input, Tracer& t) {
  TracedArray coins = t.array("coins", input["coins"]);
  coin_change(coins, static_cast<int>(input["amount"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/coin-change", run)

}  // namespace
