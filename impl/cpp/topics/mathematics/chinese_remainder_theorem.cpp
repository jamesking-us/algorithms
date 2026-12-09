// Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time.
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int A = 0, M = 1, CHECK = 2;  // the columns of the congruence table
const int X = 0, MODULUS = 1, GCD = 2, INVERSE = 3, K = 4;  // the columns of the table of combined congruences

// g, the greatest common divisor of a and b, with a·x + b·y = g.
struct Bezout {
  std::int64_t g, x, y;
};

// Extended Euclid (its own topic).
Bezout extended_gcd(std::int64_t a, std::int64_t b) {
  std::int64_t old_r = a, r = b;
  std::int64_t old_x = 1, x = 0;
  std::int64_t old_y = 0, y = 1;
  while (r != 0) {
    const std::int64_t q = old_r / r;
    const std::int64_t next_r = old_r - q * r;
    old_r = r;
    r = next_r;
    const std::int64_t next_x = old_x - q * x;
    old_x = x;
    x = next_x;
    const std::int64_t next_y = old_y - q * y;
    old_y = y;
    y = next_y;
  }
  return {old_r, old_x, old_y};
}

// The remainder of a divided by m, from 0 to m - 1 even when a is negative.
std::int64_t floor_mod(std::int64_t a, std::int64_t m) { return (a % m + m) % m; }

// Return x and M: every number ≡ x (mod M) satisfies all the congruences x ≡ a (mod m), or nothing if none does.
// Each pair is {a, m} with 0 <= a < m. The least common multiple of the moduli must be below 2^31.
std::optional<std::pair<int, int>> chinese_remainder(const std::vector<std::pair<int, int>>& congruences, Tracer& t) {
  const int count = static_cast<int>(congruences.size());
  std::vector<std::string> row_labels;
  for (int i = 0; i < count; i++) {
    row_labels.push_back(std::to_string(i + 1));
  }
  TracedGrid table = t.table("congruences", row_labels, {"a", "m", "x mod m"});
  for (int i = 0; i < count; i++) {
    table.set(i, A, congruences[static_cast<std::size_t>(i)].first);
    table.set(i, M, congruences[static_cast<std::size_t>(i)].second);
  }
  std::vector<std::string> step_labels{"1"};
  for (int i = 1; i < count; i++) {
    step_labels.push_back("1 to " + std::to_string(i + 1));
  }
  TracedGrid steps = t.table("combined", step_labels, {"x", "M", "g", "inverse", "k"});
  std::int64_t x = table.get(0, A);  // the first congruence on its own: x ≡ a (mod m)
  std::int64_t modulus = table.get(0, M);
  steps.set(0, X, static_cast<int>(x));
  steps.set(0, MODULUS, static_cast<int>(modulus));
  for (int i = 1; i < count; i++) {
    const std::int64_t a = table.get(i, A);
    const std::int64_t m = table.get(i, M);
    // Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
    const Bezout found = extended_gcd(modulus, m);  // modulus·u + m·v = g
    const std::int64_t g = found.g;
    steps.set(i, GCD, static_cast<int>(g));
    const std::int64_t difference = a - x;
    if (difference % g != 0) {
      // modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
      steps.mark(i, GCD, "rejected");
      t.note(std::to_string(g) + " divides both moduli but not " + std::to_string(a) + " − " + std::to_string(x) +
             " = " + std::to_string(difference) + ": no number satisfies them all");
      return std::nullopt;
    }
    const std::int64_t step = m / g;  // k only matters modulo m / g
    const std::int64_t inverse = floor_mod(found.x, step);  // (modulus / g)·u ≡ 1 (mod m / g)
    steps.set(i, INVERSE, static_cast<int>(inverse));
    const std::int64_t k = floor_mod(difference / g, step) * inverse % step;
    steps.set(i, K, static_cast<int>(k));
    x = x + modulus * k;
    modulus = modulus / g * m;  // the least common multiple of the moduli so far
    steps.set(i, X, static_cast<int>(x));
    steps.set(i, MODULUS, static_cast<int>(modulus));
    t.note("x = " + std::to_string(x) + " works for congruences 1 to " + std::to_string(i + 1) +
           ", and so does every number that differs from it by a multiple of " + std::to_string(modulus));
  }
  steps.mark(count - 1, X, "path");
  steps.mark(count - 1, MODULUS, "path");
  for (int i = 0; i < count; i++) {  // check: divide x by each modulus
    const int m = table.get(i, M);
    table.set(i, CHECK, static_cast<int>(x % m));
    table.mark(i, CHECK, "done");
  }
  return std::make_pair(static_cast<int>(x), static_cast<int>(modulus));
}

void run(const Json& input, Tracer& t) {
  std::vector<std::pair<int, int>> congruences;
  for (const Json& pair : input["congruences"].as_array()) {
    congruences.emplace_back(static_cast<int>(pair[0].as_int()), static_cast<int>(pair[1].as_int()));
  }
  chinese_remainder(congruences, t);
}

ALGOVIZ_TOPIC("mathematics/chinese-remainder-theorem", run)

}  // namespace
