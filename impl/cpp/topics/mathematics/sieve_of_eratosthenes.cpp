// Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the primes up to n. The table shows 1..n in reading order, with 1 left blank.
std::vector<int> sieve_of_eratosthenes(TracedGrid& numbers, Tracer& t, int n) {
  std::vector<bool> crossed_out(n + 1, false);
  std::vector<int> primes;
  for (int p = 2; p <= n; p++) {
    if (crossed_out[p]) {
      continue;  // p is a multiple of a smaller prime
    }
    primes.push_back(p);
    t.set("p", p);
    numbers.mark_cell(p - 1, "done");  // nothing smaller divides p: it is prime
    for (long long multiple = 1LL * p * p; multiple <= n; multiple += p) {  // smaller multiples have a smaller prime factor
      crossed_out[multiple] = true;
      numbers.mark_cell(static_cast<int>(multiple) - 1, "rejected");
    }
  }
  return primes;
}

void run(const Json& input, Tracer& t) {
  TracedGrid numbers = t.grid("numbers", input["numbers"]);
  sieve_of_eratosthenes(numbers, t, static_cast<int>(input["n"].as_int()));
}

ALGOVIZ_TOPIC("mathematics/sieve-of-eratosthenes", run)

}  // namespace
