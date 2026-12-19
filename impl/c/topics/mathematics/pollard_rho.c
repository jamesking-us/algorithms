// Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n.
#include "algoviz/topic.h"

enum { X = 0, Y = 1, GAP = 2, GCD = 3, X_MOD = 4, Y_MOD = 5 };  // the columns of each attempt's table
enum { MOST_ATTEMPTS = 20 };

static int gcd(int a, int b) {
  while (b != 0) {
    const int r = a % b;
    a = b;
    b = r;
  }
  return a;
}

// The next number in the sequence. n is below 2^31, so x·x is below 2^62.
static int step(int x, int c, int n) { return (int)(((int64_t)x * x + c) % n); }

// How many steps the attempt with this c takes, so that its table has a row for each.
static int count_steps(int n, int c, int start) {
  int x = start, y = start;
  int d = 1;
  int steps = 0;
  while (d == 1) {
    x = step(x, c, n);
    y = step(step(y, c, n), c, n);
    d = gcd(abs(x - y), n);
    steps++;
  }
  return steps;
}

// Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails.
static int attempt(int n, int c, int start, AvTracer *t) {
  const int rows = count_steps(n, c, start) + 1;
  const char **row_labels = AV_NEW(const char *, rows);
  for (int i = 0; i < rows; i++) {
    row_labels[i] = av_format("%d", i);
  }
  AvGrid *table = av_table(t, av_format("c = %d", c), row_labels, rows,
                           ((const char *[]){"x", "y", "|x − y|", "gcd", "x mod p", "y mod p"}), 6);
  int x = start, y = start;  // the tortoise x moves one step at a time, the hare y two
  av_grid_set(table, 0, X, x);
  av_grid_set(table, 0, Y, y);
  int d = 1;
  int i = 0;
  while (d == 1) {
    x = step(x, c, n);
    y = step(step(y, c, n), c, n);
    i++;
    av_grid_set(table, i, X, x);
    av_grid_set(table, i, Y, y);
    const int gap = abs(x - y);
    av_grid_set(table, i, GAP, gap);
    // Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
    // have met modulo p, p divides their gap, and the greatest common divisor gives it away.
    d = gcd(gap, n);
    av_grid_set(table, i, GCD, d);
  }
  if (d == n) {
    av_grid_mark(table, i, GCD, "rejected");
    av_notef(t, "x and y met modulo n itself, so the gcd is %d: no factor this time. Try again with c = %d", n, c + 1);
    return d;
  }
  av_grid_mark(table, i, GCD, "path");
  av_notef(t, "%d divides %d. Modulo %d, the two sequences had already met while x and y were still different", d, n, d);
  for (int row = 0; row < rows; row++) {
    av_grid_set(table, row, X_MOD, av_grid_value(table, row, X) % d);
    av_grid_set(table, row, Y_MOD, av_grid_value(table, row, Y) % d);
  }
  av_grid_mark(table, i, X_MOD, "path");
  av_grid_mark(table, i, Y_MOD, "path");
  return d;
}

// Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31.
static int pollard_rho(int n, int start, AvTracer *t) {
  for (int c = 1; c <= MOST_ATTEMPTS; c++) {
    av_set(t, "c", av_int(c));
    const int d = attempt(n, c, start, t);
    if (d != n) {
      av_notef(t, "%d = %d × %d", n, d, n / d);
      return d;
    }
  }
  return n;
}

static void run(const AvJson *input, AvTracer *t) {
  pollard_rho((int)av_get_int(input, "n"), (int)av_get_int(input, "start"), t);
}

ALGOVIZ_TOPIC("mathematics/pollard-rho", run);
