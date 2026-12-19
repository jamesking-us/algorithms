// Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
// prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once.
#include "algoviz/topic.h"

enum { PRIME = 0, POWER = 1, PHI = 2 };  // the columns of the factor table
enum { WIDTH = 10 };  // numbers per row of the sieve table, so that k sits in row k / 10, column k % 10

// How many different primes divide n, so that the factor table has a row for each.
static int count_prime_factors(int n) {
  int count = 0;
  for (int64_t p = 2; p * p <= n; p++) {
    if (n % p == 0) {
      count++;
      while (n % p == 0) {
        n /= (int)p;
      }
    }
  }
  return count + (n > 1 ? 1 : 0);
}

// Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.
// n must be from 1 to 2^31 - 1.
static int totient(int n, AvTracer *t) {
  const int rows = count_prime_factors(n);
  const char **row_labels = AV_NEW(const char *, rows + 1);
  row_labels[0] = "start";
  for (int i = 0; i < rows; i++) {
    row_labels[i + 1] = av_format("%d", i + 1);
  }
  AvGrid *table = av_table(t, av_format("factors of %d", n), row_labels, rows + 1, ((const char *[]){"p", "power", "φ"}), 3);
  int phi = n;  // start from all n numbers, then strike out the multiples of each prime factor in turn
  av_grid_set(table, 0, PHI, phi);
  int row = 0;
  int rest = n;  // what is left of n once the primes found so far are divided out
  // p * p is computed in 64 bits: for a prime rest near 2^31, p passes 46340 and p * p passes 2^31.
  for (int64_t p = 2; p * p <= rest; p++) {  // a composite rest has a prime factor no larger than its square root
    const int prime = (int)p;
    if (rest % prime == 0) {
      int power = 0;
      while (rest % prime == 0) {
        rest /= prime;
        power++;
      }
      phi = phi / prime * (prime - 1);  // one number in every p is a multiple of p: keep the other p - 1
      row++;
      av_grid_set(table, row, PRIME, prime);
      av_grid_set(table, row, POWER, power);
      av_grid_set(table, row, PHI, phi);
    }
  }
  if (rest > 1) {  // what is left has no factor up to its square root: it is a prime
    phi = phi / rest * (rest - 1);
    row++;
    av_grid_set(table, row, PRIME, rest);
    av_grid_set(table, row, POWER, 1);
    av_grid_set(table, row, PHI, phi);
  }
  av_grid_mark(table, row, PHI, "path");
  av_notef(t, "φ(%d) = %d: that many numbers from 1 to %d share no factor with it", n, phi, n);
  return phi;
}

// The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank.
static AvJson *sieve_table(int n) {
  int count = n + 1;
  while (count % WIDTH != 0) count++;
  AvJson *spec = av_json_object();
  AvJson *rows = av_json_put(spec, "values", av_json(av_json_array()));
  AvJson *row_labels = av_json_put(spec, "row_labels", av_json(av_json_array()));
  for (int k = 0; k < count; k += WIDTH) {
    AvJson *row = av_json_array();
    for (int j = k; j < k + WIDTH; j++) {
      av_json_push(row, j >= 1 && j <= n ? av_int(j) : av_null());
    }
    av_json_push(rows, av_json(row));
    av_json_push(row_labels, av_str(av_format("%d", k)));
  }
  AvJson *col_labels = av_json_put(spec, "col_labels", av_json(av_json_array()));
  for (int c = 0; c < WIDTH; c++) {
    av_json_push(col_labels, av_str(av_format("+%d", c)));
  }
  return spec;
}

// Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p).
static void totient_sieve(AvGrid *phi, int n, AvTracer *t) {
  for (int p = 2; p <= n; p++) {
    if (av_grid_get(phi, av_grid_row(phi, p), av_grid_col(phi, p)) != p) {
      continue;  // a smaller prime has already changed it, so p is not prime
    }
    av_set(t, "p", av_int(p));
    av_grid_mark_cell(phi, p, "done");  // untouched by every smaller prime: p is prime
    for (int multiple = p; multiple <= n; multiple += p) {
      const int value = av_grid_get(phi, av_grid_row(phi, multiple), av_grid_col(phi, multiple));
      av_grid_set_cell(phi, multiple, value / p * (p - 1));  // exact: only smaller primes have divided it, so p still does
    }
  }
  av_set(t, "p", av_null());
}

static void run(const AvJson *input, AvTracer *t) {
  const int number = (int)av_get_int(input, "number");
  totient(number, t);
  const int n = (int)av_get_int(input, "n");
  AvGrid *phi = av_grid(t, "phi", sieve_table(n));
  av_notef(t, "Now every number up to %d at once: phi[k] starts at k, found at row label + column label", n);
  totient_sieve(phi, n, t);
  if (number <= n) {
    av_grid_mark_cell(phi, number, "target");
    const int value = av_grid_get(phi, av_grid_row(phi, number), av_grid_col(phi, number));
    av_notef(t, "The sieve agrees: phi[%d] = %d", number, value);
  }
}

ALGOVIZ_TOPIC("mathematics/euler-totient", run);
