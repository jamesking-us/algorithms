// Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error.
int integer_square_root(int n) {
  if (n < 2) {
    return n;
  }
  std::int64_t x = n;
  std::int64_t y = (x + 1) / 2;
  while (y < x) {  // each step comes down towards √n and stops at the first estimate that does not decrease
    x = y;
    y = (x + n / x) / 2;
  }
  return static_cast<int>(x);
}

// The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank.
Json number_table(int first, int last, int width) {
  std::vector<Json> numbers;
  for (std::int64_t k = first; k <= last; k++) {
    numbers.push_back(k >= 2 ? Json(k) : Json());
  }
  while (numbers.size() % static_cast<std::size_t>(width) != 0) {
    numbers.push_back(Json());
  }
  Json::Array rows;
  for (std::size_t k = 0; k < numbers.size(); k += static_cast<std::size_t>(width)) {
    rows.push_back(Json(Json::Array(numbers.begin() + static_cast<std::ptrdiff_t>(k),
                                    numbers.begin() + static_cast<std::ptrdiff_t>(k) + width)));
  }
  return Json(Json::Object{{"values", Json(std::move(rows))}});
}

// The primes up to limit, by the ordinary sieve of Eratosthenes.
std::vector<int> base_primes(int limit, Tracer& t) {
  const int shown = std::max(limit, 1);  // the table has at least one cell, for 1
  TracedGrid base = t.grid("base", number_table(1, shown, std::min(shown, 10)));
  std::vector<bool> crossed_out(static_cast<std::size_t>(limit) + 1, false);
  std::vector<int> primes;
  for (int p = 2; p <= limit; p++) {
    if (crossed_out[static_cast<std::size_t>(p)]) {
      continue;
    }
    primes.push_back(p);
    base.mark_cell(p - 1, "done");
    for (int multiple = p * p; multiple <= limit; multiple += p) {
      crossed_out[static_cast<std::size_t>(multiple)] = true;
      base.mark_cell(multiple - 1, "rejected");
    }
  }
  return primes;
}

// Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31.
std::vector<int> segmented_sieve(int low, int high, int block, Tracer& t) {
  const int limit = integer_square_root(high);  // a composite up to high has a prime factor no larger than this
  t.set("√high", limit);
  const std::vector<int> primes = base_primes(limit, t);
  TracedGrid segments = t.grid("segments", number_table(low, high, block));
  std::vector<int> found;
  // Positions are 64-bit: near 2^31, lo + block and the multiples of p would overflow an int.
  for (std::int64_t lo = low; lo <= high; lo += block) {
    const std::int64_t hi = std::min<std::int64_t>(lo + block - 1, high);
    t.enter("segment", {{"lo", lo}, {"hi", hi}});
    std::vector<bool> crossed_out(static_cast<std::size_t>(hi - lo + 1), false);  // memory for one block only
    for (int p : primes) {
      if (static_cast<std::int64_t>(p) * p > hi) {
        break;  // this prime, and every later one, has no composite multiple to cross out here
      }
      // The first multiple of p in the block, but never p itself.
      const std::int64_t first = std::max<std::int64_t>(static_cast<std::int64_t>(p) * p, (lo + p - 1) / p * p);
      t.set("p", p);
      t.set("first multiple", first);
      for (std::int64_t multiple = first; multiple <= hi; multiple += p) {
        crossed_out[static_cast<std::size_t>(multiple - lo)] = true;
        segments.mark_cell(static_cast<int>(multiple - low), "rejected");
      }
    }
    for (std::int64_t k = lo; k <= hi; k++) {
      if (k >= 2 && !crossed_out[static_cast<std::size_t>(k - lo)]) {
        found.push_back(static_cast<int>(k));
        segments.mark_cell(static_cast<int>(k - low), "done");
      }
    }
    t.set("p", Json());
    t.set("first multiple", Json());
    t.exit();
  }
  t.note(std::to_string(found.size()) + " primes from " + std::to_string(low) + " to " + std::to_string(high) +
         ", using " + std::to_string(primes.size()) + " base primes and " + std::to_string(block) +
         " flags at a time");
  return found;
}

void run(const Json& input, Tracer& t) {
  segmented_sieve(static_cast<int>(input["low"].as_int()), static_cast<int>(input["high"].as_int()),
                  static_cast<int>(input["block"].as_int()), t);
}

ALGOVIZ_TOPIC("mathematics/segmented-sieve", run)

}  // namespace
