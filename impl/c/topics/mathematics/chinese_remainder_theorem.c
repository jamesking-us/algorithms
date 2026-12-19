// Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time.
#include "algoviz/topic.h"

enum { A = 0, M = 1, CHECK = 2 };                            // the columns of the congruence table
enum { X = 0, MODULUS = 1, GCD = 2, INVERSE = 3, K = 4 };    // the columns of the table of combined congruences

// g, the greatest common divisor of a and b, with a·x + b·y = g.
typedef struct {
  int64_t g, x, y;
} Bezout;

// Extended Euclid (its own topic).
static Bezout extended_gcd(int64_t a, int64_t b) {
  int64_t old_r = a, r = b;
  int64_t old_x = 1, x = 0;
  int64_t old_y = 0, y = 1;
  while (r != 0) {
    const int64_t q = old_r / r;
    const int64_t next_r = old_r - q * r;
    old_r = r;
    r = next_r;
    const int64_t next_x = old_x - q * x;
    old_x = x;
    x = next_x;
    const int64_t next_y = old_y - q * y;
    old_y = y;
    y = next_y;
  }
  return (Bezout){old_r, old_x, old_y};
}

// The remainder of a divided by m, from 0 to m - 1 even when a is negative.
static int64_t floor_mod(int64_t a, int64_t m) { return (a % m + m) % m; }

// Return true and set *x_out and *m_out: every number ≡ x (mod M) satisfies all the congruences
// x ≡ a (mod m), or false if none does. Each pair is {a, m} with 0 <= a < m. The least common
// multiple of the moduli must be below 2^31.
static bool chinese_remainder(const int *as, const int *ms, int count, AvTracer *t, int *x_out, int *m_out) {
  const char **row_labels = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) {
    row_labels[i] = av_format("%d", i + 1);
  }
  AvGrid *table = av_table(t, "congruences", row_labels, count, ((const char *[]){"a", "m", "x mod m"}), 3);
  for (int i = 0; i < count; i++) {
    av_grid_set(table, i, A, as[i]);
    av_grid_set(table, i, M, ms[i]);
  }
  const char **step_labels = AV_NEW(const char *, count);
  step_labels[0] = "1";
  for (int i = 1; i < count; i++) {
    step_labels[i] = av_format("1 to %d", i + 1);
  }
  AvGrid *steps = av_table(t, "combined", step_labels, count, ((const char *[]){"x", "M", "g", "inverse", "k"}), 5);
  int64_t x = av_grid_get(table, 0, A);  // the first congruence on its own: x ≡ a (mod m)
  int64_t modulus = av_grid_get(table, 0, M);
  av_grid_set(steps, 0, X, (int)x);
  av_grid_set(steps, 0, MODULUS, (int)modulus);
  for (int i = 1; i < count; i++) {
    const int64_t a = av_grid_get(table, i, A);
    const int64_t m = av_grid_get(table, i, M);
    // Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
    const Bezout found = extended_gcd(modulus, m);  // modulus·u + m·v = g
    const int64_t g = found.g;
    av_grid_set(steps, i, GCD, (int)g);
    const int64_t difference = a - x;
    if (difference % g != 0) {
      // modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
      av_grid_mark(steps, i, GCD, "rejected");
      av_notef(t, "%lld divides both moduli but not %lld − %lld = %lld: no number satisfies them all", (long long)g,
               (long long)a, (long long)x, (long long)difference);
      return false;
    }
    const int64_t step = m / g;                             // k only matters modulo m / g
    const int64_t inverse = floor_mod(found.x, step);       // (modulus / g)·u ≡ 1 (mod m / g)
    av_grid_set(steps, i, INVERSE, (int)inverse);
    const int64_t k = floor_mod(difference / g, step) * inverse % step;
    av_grid_set(steps, i, K, (int)k);
    x = x + modulus * k;
    modulus = modulus / g * m;  // the least common multiple of the moduli so far
    av_grid_set(steps, i, X, (int)x);
    av_grid_set(steps, i, MODULUS, (int)modulus);
    av_notef(t, "x = %lld works for congruences 1 to %d, and so does every number that differs from it by a multiple of %lld",
             (long long)x, i + 1, (long long)modulus);
  }
  av_grid_mark(steps, count - 1, X, "path");
  av_grid_mark(steps, count - 1, MODULUS, "path");
  for (int i = 0; i < count; i++) {  // check: divide x by each modulus
    const int m = av_grid_get(table, i, M);
    av_grid_set(table, i, CHECK, (int)(x % m));
    av_grid_mark(table, i, CHECK, "done");
  }
  *x_out = (int)x;
  *m_out = (int)modulus;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "congruences");
  int count = av_len(list);
  int *as = AV_NEW(int, count);
  int *ms = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    as[i] = (int)av_at_int(av_at(list, i), 0);
    ms[i] = (int)av_at_int(av_at(list, i), 1);
  }
  int x, modulus;
  chinese_remainder(as, ms, count, t, &x, &modulus);
}

ALGOVIZ_TOPIC("mathematics/chinese-remainder-theorem", run);
