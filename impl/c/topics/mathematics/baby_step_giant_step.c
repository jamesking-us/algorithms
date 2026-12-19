// Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//
// Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
// a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
// steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
#include <stdbool.h>

#include "algoviz/topic.h"

enum { BABY = 0, GIANT = 1 };  // the rows of the steps table

// base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31.
static long long power_mod(long long base, long long exponent, long long modulus) {
  long long result = 1 % modulus;
  base %= modulus;
  while (exponent > 0) {
    if (exponent % 2 == 1) {
      result = result * base % modulus;
    }
    base = base * base % modulus;
    exponent /= 2;
  }
  return result;
}

// The exponent stored with key in the table, or −1 if key is not there.
static int find_exponent(AvBuckets *table, int key) {
  const int bucket = key % av_buckets_count(table);
  av_buckets_probe(table, bucket);
  for (int i = 0; i < av_buckets_size(table, bucket); i++) {
    if (av_buckets_key(table, bucket, i) == key) {
      return av_buckets_value(table, bucket, i);
    }
  }
  return -1;
}

// Put the smallest x ≥ 0 with a^x ≡ b (mod p) in *found and return true, or return false if there is none.
//
// p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
// the m = ⌈√p⌉ steps.
static bool discrete_log(int a, int b, int p, AvBuckets *table, AvGrid *steps, AvTracer *t, int *found) {
  const int m = av_grid_cols(steps);
  av_set(t, "m", av_int(m));
  // Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
  int value = 1;
  for (int j = 0; j < m; j++) {
    av_grid_set(steps, BABY, j, value);
    if (find_exponent(table, value) >= 0) {
      av_grid_mark(steps, BABY, j, "rejected");  // a repeat: the smaller exponent is already stored
    } else {
      av_buckets_put_value(table, value % av_buckets_count(table), value, j);
    }
    value = (int)(1LL * value * a % p);
  }
  // Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
  const int factor = (int)power_mod(power_mod(a, p - 2, p), m, p);  // a^(−m): by Fermat, a^(p−2) is the inverse of a
  av_set(t, "a^(-m)", av_int(factor));
  int gamma = b % p;
  for (int i = 0; i < m; i++) {
    av_grid_set(steps, GIANT, i, gamma);
    const int j = find_exponent(table, gamma);
    if (j >= 0) {
      av_grid_mark(steps, BABY, j, "path");
      av_grid_mark(steps, GIANT, i, "path");
      const int x = i * m + j;
      av_set(t, "x", av_int(x));
      av_notef(t, "%d^%d ≡ %d · %d^(-%d·%d) (mod %d), so %d^(%d·%d + %d) ≡ %d: x = %d", a, j, b, a, m, i, p, a, i, m, j,
               b, x);
      *found = x;
      return true;
    }
    av_grid_mark(steps, GIANT, i, "visited");
    gamma = (int)(1LL * gamma * factor % p);
  }
  av_notef(t, "No giant step meets a baby step: no power of %d is %d modulo %d", a, b, p);
  return false;
}

// m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p.
static int steps_for(int p) {
  int m = 1;
  while (1LL * m * m < p) {
    m++;
  }
  return m;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Repeat");
  const int a = (int)av_get_int(input, "a");
  const int b = (int)av_get_int(input, "b");
  const int p = (int)av_get_int(input, "p");
  av_set(t, "a", av_int(a));
  av_set(t, "b", av_int(b));
  av_set(t, "p", av_int(p));
  const int m = steps_for(p);
  AvBuckets *table = av_buckets(t, "baby steps", (int)av_get_int(input, "buckets"));
  const char **columns = AV_NEW(const char *, m);
  for (int k = 0; k < m; k++) {
    columns[k] = av_format("%d", k);
  }
  AvGrid *steps = av_table(t, "steps", ((const char *[]){"a^j", "b·a^(-m·i)"}), 2, columns, m);
  int x;
  discrete_log(a, b, p, table, steps, t, &x);
}

ALGOVIZ_TOPIC("mathematics/baby-step-giant-step", run);
