// Coin change: the fewest coins that add up to an amount, built up from smaller amounts.
#include "algoviz/topic.h"

// Return a shortest list of coins that add up to amount, or false if no list does.
static bool coin_change(AvArray *coins, int amount, AvTracer *t, AvInts *chosen) {
  const int impossible = amount + 1;  // every coin is worth at least 1, so no real answer uses this many
  int *unknown = AV_NEW(int, amount + 1);
  for (int a = 0; a <= amount; a++) unknown[a] = impossible;
  unknown[0] = 0;
  AvArray *dp = av_array(t, "dp", unknown, amount + 1);  // dp[a]: the fewest coins that make a
  AvArray *used = av_array(t, "used", AV_NEW(int, amount + 1), amount + 1);  // used[a]: the coin added last to make a

  for (int a = 1; a <= amount; a++) {
    av_array_pointer(dp, "amount", a);
    int best = impossible;
    int best_coin = 0;
    for (int k = 0; k < av_array_size(coins); k++) {
      int coin = av_array_get(coins, k);
      if (coin <= a) {
        int candidate = av_array_get(dp, a - coin) + 1;  // make a - coin, then add this coin
        if (candidate < best) {
          best = candidate;
          best_coin = coin;
        }
      }
    }
    if (best < impossible) {
      av_array_set(dp, a, best);
      av_array_set(used, a, best_coin);
    } else {
      av_array_mark(dp, a, "rejected");
    }
  }

  int fewest = av_array_get(dp, amount);
  if (fewest == impossible) {
    av_note(t, "No combination of these coins makes the amount");
    return false;
  }
  av_set(t, "fewest coins", av_int(fewest));

  // Walk back: each step removes the coin that was added last.
  int remaining = amount;
  while (remaining > 0) {
    int coin = av_array_get(used, remaining);
    av_array_mark(used, remaining, "path");
    av_push(chosen, coin);
    remaining -= coin;
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *coins = av_array_json(t, "coins", av_get(input, "coins"));
  AvInts chosen = {0};
  coin_change(coins, (int)av_get_int(input, "amount"), t, &chosen);
}

ALGOVIZ_TOPIC("dynamic-programming/coin-change", run);
