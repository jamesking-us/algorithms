// The Miller-Rabin primality test: look for a base whose powers prove that n is composite.
#include "algoviz/topic.h"

static const int kBases[] = {2, 3, 5, 7};  // no composite below 3,215,031,751 fools all four

// base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1.
static int64_t power_mod(int64_t base, int64_t exponent, int64_t modulus) {
  int64_t result = 1;
  int64_t square = base % modulus;
  while (exponent > 0) {
    if (exponent % 2 == 1) {
      result = result * square % modulus;
    }
    square = square * square % modulus;
    exponent /= 2;
  }
  return result;
}

// Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits.
static bool is_prime(int64_t n, AvTracer *t) {
  const long long number = (long long)n;
  if (n < 2) {
    av_notef(t, "%lld is below 2, and the primes start at 2", number);
    return false;
  }
  if (n % 2 == 0) {
    if (n == 2) {
      av_note(t, "2 is the only even prime");
    } else {
      av_notef(t, "%lld is even: 2 divides it", number);
    }
    return n == 2;
  }

  // Write n - 1 as d times a power of two, with d odd.
  int64_t d = n - 1;
  int s = 0;
  av_set(t, "d", av_int(d));
  av_set(t, "s", av_int(s));
  while (d % 2 == 0) {
    d /= 2;
    s++;
    av_set(t, "d", av_int(d));
    av_set(t, "s", av_int(s));
  }
  av_notef(t, "%lld − 1 = %lld × %lld, and %lld is odd", number, (long long)d, (long long)((int64_t)1 << s), (long long)d);

  AvInts bases = {0};
  AvStrs base_labels = {0};
  for (int k = 0; k < 4; k++) {
    if (kBases[k] < n) {
      av_push(&bases, kBases[k]);
      av_push(&base_labels, av_format("%d", kBases[k]));
    }
  }
  const char **exponents = AV_NEW(const char *, s);
  for (int r = 0; r < s; r++) {
    exponents[r] = av_format("%lld", (long long)(d << r));  // d, 2d, 4d, ... up to (n - 1) / 2
  }
  AvGrid *powers = av_table(t, "powers", base_labels.items, base_labels.len, exponents, s);  // powers[a][e] = a^e mod n
  AvList *witnesses = av_list(t, "witnesses", NULL);
  for (int row = 0; row < bases.len; row++) {
    int64_t x = power_mod(bases.items[row], d, n);
    av_grid_set(powers, row, 0, (int)x);
    int column = 0;
    bool passed = x == 1 || x == n - 1;
    while (!passed && column < s - 1) {
      x = x * x % n;  // the next power in the row is the square of this one
      column++;
      av_grid_set(powers, row, column, (int)x);
      passed = x == n - 1;
    }
    if (passed) {
      av_grid_mark(powers, row, column, "done");  // a prime would do this too: the base says nothing against n
    } else {
      av_grid_mark(powers, row, column, "rejected");  // no prime leaves such a row: n is composite
      av_list_append(witnesses, bases.items[row]);
    }
  }

  const bool prime = av_list_size(witnesses) == 0;
  av_set(t, "prime", av_str(prime ? "yes" : "no"));
  if (prime) {
    av_notef(t, "No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: %lld is prime",
             number);
  } else {
    av_notef(t, "One witness is proof enough: %lld is composite", number);
  }
  return prime;
}

static void run(const AvJson *input, AvTracer *t) { is_prime(av_get_int(input, "n"), t); }

ALGOVIZ_TOPIC("mathematics/miller-rabin", run);
