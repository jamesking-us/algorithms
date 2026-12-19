// Rod cutting: cut a rod into pieces that sell for the most in total.
#include "algoviz/topic.h"

// price[k] is what a piece of length k sells for; price[0] is 0.
//
// Return the lengths of the pieces that earn the most from a rod of length price.size() - 1.
static AvInts rod_cutting(AvArray *price, AvTracer *t) {
  const int n = av_array_size(price) - 1;
  AvArray *dp = av_array(t, "dp", AV_NEW(int, n + 1), n + 1);  // dp[length]: the most a rod of that length can earn
  AvArray *cut = av_array(t, "cut", AV_NEW(int, n + 1), n + 1);  // cut[length]: the piece to cut off first to earn it

  for (int length = 1; length <= n; length++) {
    av_array_pointer(dp, "length", length);
    int best = -1;
    int best_piece = 0;
    for (int piece = 1; piece <= length; piece++) {
      int sold = av_array_get(price, piece);
      int rest = av_array_get(dp, length - piece);
      if (sold + rest > best) {
        best = sold + rest;
        best_piece = piece;
      }
    }
    av_array_set(dp, length, best);
    av_array_set(cut, length, best_piece);
  }
  int revenue = av_array_get(dp, n);
  av_set(t, "revenue", av_int(revenue));

  // Walk back: cut off the recorded first piece, then do the same with what is left.
  AvInts pieces = {0};
  int remaining = n;
  while (remaining > 0) {
    int piece = av_array_get(cut, remaining);
    av_array_mark(cut, remaining, "path");
    av_push(&pieces, piece);
    remaining -= piece;
  }
  return pieces;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *input_prices = av_get(input, "prices");
  const int count = av_len(input_prices);
  int *prices = AV_NEW(int, count + 1);
  for (int k = 0; k < count; k++) {
    prices[k + 1] = (int)av_at_int(input_prices, k);
  }
  AvArray *price = av_array(t, "price", prices, count + 1);
  rod_cutting(price, t);
}

ALGOVIZ_TOPIC("dynamic-programming/rod-cutting", run);
