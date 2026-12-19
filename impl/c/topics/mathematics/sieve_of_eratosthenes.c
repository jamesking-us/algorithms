// Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.
#include "algoviz/topic.h"

// Return the primes up to n. The table shows 1..n in reading order, with 1 left blank.
static AvInts sieve_of_eratosthenes(AvGrid *numbers, AvTracer *t, int n) {
  bool *crossed_out = AV_NEW(bool, n + 1);
  AvInts primes = {0};
  for (int p = 2; p <= n; p++) {
    if (crossed_out[p]) {
      continue;  // p is a multiple of a smaller prime
    }
    av_push(&primes, p);
    av_set(t, "p", av_int(p));
    av_grid_mark_cell(numbers, p - 1, "done");  // nothing smaller divides p: it is prime
    for (long long multiple = 1LL * p * p; multiple <= n; multiple += p) {  // smaller multiples have a smaller prime factor
      crossed_out[multiple] = true;
      av_grid_mark_cell(numbers, (int)multiple - 1, "rejected");
    }
  }
  return primes;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *numbers = av_grid(t, "numbers", av_get(input, "numbers"));
  sieve_of_eratosthenes(numbers, t, (int)av_get_int(input, "n"));
}

ALGOVIZ_TOPIC("mathematics/sieve-of-eratosthenes", run);
