// Rod cutting: cut a rod into pieces that sell for the most in total.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// price[k] is what a piece of length k sells for; price[0] is 0.
//
// Return the lengths of the pieces that earn the most from a rod of length price.size() - 1.
std::vector<int> rod_cutting(TracedArray& price, Tracer& t) {
  const int n = price.size() - 1;
  TracedArray dp = t.array("dp", std::vector<int>(n + 1, 0));  // dp[length]: the most a rod of that length can earn
  TracedArray cut = t.array("cut", std::vector<int>(n + 1, 0));  // cut[length]: the piece to cut off first to earn it

  for (int length = 1; length <= n; length++) {
    dp.pointer("length", length);
    int best = -1;
    int best_piece = 0;
    for (int piece = 1; piece <= length; piece++) {
      int sold = price.get(piece);
      int rest = dp.get(length - piece);
      if (sold + rest > best) {
        best = sold + rest;
        best_piece = piece;
      }
    }
    dp.set(length, best);
    cut.set(length, best_piece);
  }
  int revenue = dp.get(n);
  t.set("revenue", revenue);

  // Walk back: cut off the recorded first piece, then do the same with what is left.
  std::vector<int> pieces;
  int remaining = n;
  while (remaining > 0) {
    int piece = cut.get(remaining);
    cut.mark(remaining, "path");
    pieces.push_back(piece);
    remaining -= piece;
  }
  return pieces;
}

void run(const Json& input, Tracer& t) {
  std::vector<int> prices{0};
  for (int p : input["prices"].as_int_vector()) {
    prices.push_back(p);
  }
  TracedArray price = t.array("price", prices);
  rod_cutting(price, t);
}

ALGOVIZ_TOPIC("dynamic-programming/rod-cutting", run)

}  // namespace
