// Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
// degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
// at x = 0, while k - 1 shares fit every possible secret equally well.
#include <stdint.h>

#include "algoviz/topic.h"

enum { X, Y, NUMERATOR, DENOMINATOR, INVERSE, TERM };  // columns of the interpolation table

// The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p.
static int inverse(int a, int p) {
  int r_old = a, r = p;
  int s_old = 1, s = 0;  // r_old = s_old * a (mod p) and r = s * a (mod p) throughout
  while (r != 0) {
    const int q = r_old / r;
    const int r_next = r_old - q * r;
    r_old = r;
    r = r_next;
    const int s_next = s_old - q * s;
    s_old = s;
    s = s_next;
  }
  return (s_old % p + p) % p;
}

// A short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits.
static int check_value(int secret) {
  uint32_t h = 2166136261u;
  for (const char *ch = av_format("%d", secret); *ch != '\0'; ch++) {
    h ^= (uint32_t)*ch;
    h *= 16777619u;
  }
  return (int)(h & 0xFFFFu);
}

static const char *hex4(int value) { return av_format("%04x", value); }

// The polynomial's value at x, by Horner's rule, modulo p.
static int evaluate(const int *coefficients, int n, int x, int p) {
  int value = 0;
  for (int c = n - 1; c >= 0; c--) value = (value * x + coefficients[c]) % p;
  return value;
}

// The value at `at` of the one polynomial of degree below n through the points, by Lagrange's formula:
// the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
// With a table, each point's working is shown in its row.
static int interpolate(const int *xs, const int *ys, int n, int at, int p, AvGrid *work) {
  int total = 0;
  for (int j = 0; j < n; j++) {
    int numerator = 1;
    int denominator = 1;
    for (int m = 0; m < n; m++) {
      if (m != j) {
        numerator = numerator * ((at - xs[m] + p) % p) % p;
        denominator = denominator * ((xs[j] - xs[m] + p) % p) % p;
      }
    }
    const int inv = inverse(denominator, p);
    const int term = ys[j] * numerator % p * inv % p;
    if (work != NULL) {
      av_grid_set(work, j, NUMERATOR, numerator);
      av_grid_set(work, j, DENOMINATOR, denominator);
      av_grid_set(work, j, INVERSE, inv);
      av_grid_set(work, j, TERM, term);
    }
    total = (total + term) % p;
  }
  return total;
}

// Choose the polynomial and hand out shares 1 to n. Returns the shares table.
static AvGrid *deal(int secret, int k, int n, int p, AvPrng *prng, AvTracer *t) {
  int *coefficients = AV_NEW(int, k);
  coefficients[0] = secret;
  for (int j = 1; j < k; j++) coefficients[j] = av_prng_next_int(prng, p);
  const char **names = AV_NEW(const char *, k);
  for (int j = 0; j < k; j++) names[j] = av_format("a%d", j);
  av_labelled_array(t, "coefficients", coefficients, k, names);
  const char **columns = AV_NEW(const char *, n);
  for (int x = 1; x <= n; x++) columns[x - 1] = av_format("x=%d", x);
  AvGrid *shares = av_table(t, "shares", ((const char *[]){"dealt", "received"}), 2, columns, n);
  for (int x = 1; x <= n; x++) av_grid_set(shares, 0, x - 1, evaluate(coefficients, k, x, p));
  return shares;
}

// With one share too few, try every candidate secret: each gives a different polynomial through the shares,
// so each implies a different value for a share nobody has shown. All are equally possible.
static int guess(const AvInts *xs, const AvInts *ys, int n, int p, AvTracer *t) {
  int unseen = 1;  // the first share not shown
  while (unseen < n && av_ints_contains(xs, unseen)) unseen++;
  av_notef(t,
           "Only %d shares. Try each possible secret s: the polynomial through (0, s) and the shares exists for every s. "
           "Below, the value it gives share %d",
           xs->len, unseen);
  const char **labels = AV_NEW(const char *, p);
  for (int s = 0; s < p; s++) labels[s] = av_format("%d", s);
  AvArray *implied = av_labelled_array(t, av_format("share %d for each guess", unseen), AV_NEW(int, p), p, labels);
  int *with_x = AV_NEW(int, xs->len + 1);
  int *with_y = AV_NEW(int, ys->len + 1);
  for (int s = 0; s < p; s++) {
    with_x[0] = 0;
    with_y[0] = s;
    for (int i = 0; i < xs->len; i++) {
      with_x[i + 1] = xs->items[i];
      with_y[i + 1] = ys->items[i];
    }
    av_array_set(implied, s, interpolate(with_x, with_y, xs->len + 1, unseen, p, NULL));
  }
  av_notef(t, "Every guess fits, and each gives share %d a different value: the %d shares say nothing at all about the secret",
           unseen, xs->len);
  return -1;
}

// Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
// or -1 if too few shares were used.
static int shamir(const AvJson *input, AvTracer *t) {
  const int p = (int)av_get_int(input, "prime");
  const int k = (int)av_get_int(input, "k");
  const int n = (int)av_get_int(input, "n");
  const int secret = (int)av_get_int(input, "secret");
  av_set(t, "modulus", av_int(p));
  av_notef(t,
           "The secret, %d, is a0, the constant term of a polynomial of degree %d whose other coefficients are random. "
           "Share x is the polynomial's value at x, for x = 1 to %d",
           secret, k - 1, n);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  AvGrid *shares = deal(secret, k, n, p, &prng, t);
  const int check = check_value(secret);
  av_set(t, "check value", av_str(hex4(check)));
  const AvJson *use = av_get(input, "use");
  const AvJson *corrupt = av_get(input, "corrupt");
  AvInts xs = {0};
  AvInts ys = {0};
  for (int u = 0; u < av_len(use); u++) {
    const int x = (int)av_at_int(use, u);
    int y = av_grid_value(shares, 0, x - 1);
    for (int b = 0; b < av_len(corrupt); b++) {
      const AvJson *bad = av_at(corrupt, b);
      if (av_at_int(bad, 0) == x) y = (int)av_at_int(bad, 1);
    }
    av_grid_set(shares, 1, x - 1, y);
    if (y != av_grid_value(shares, 0, x - 1)) av_grid_mark(shares, 1, x - 1, "target");
    av_push(&xs, x);
    av_push(&ys, y);
  }
  if (av_len(use) < k) return guess(&xs, &ys, n, p, t);
  const char **rows = AV_NEW(const char *, k);
  for (int j = 0; j < k; j++) rows[j] = av_format("share x=%d", xs.items[j]);
  AvGrid *work =
      av_table(t, "interpolation", rows, k, ((const char *[]){"x", "y", "numerator", "denominator", "inverse", "term"}), 6);
  av_notef(t, "Any %d shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0", k);
  for (int j = 0; j < k; j++) {
    av_grid_set(work, j, X, xs.items[j]);
    av_grid_set(work, j, Y, ys.items[j]);
  }
  const int rebuilt = interpolate(xs.items, ys.items, k, 0, p, work);
  av_set(t, "rebuilt secret", av_int(rebuilt));
  if (check_value(rebuilt) == check) {
    av_notef(t, "The rebuilt secret is %d, and its fingerprint matches the check value %s", rebuilt, hex4(check));
  } else {
    av_notef(t,
             "The rebuilt secret is %d, but its fingerprint is %s, not the published %s: some share is wrong. "
             "Interpolation alone cannot tell which",
             rebuilt, hex4(check_value(rebuilt)), hex4(check));
  }
  return rebuilt;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Corrupted");
  shamir(input, t);
}

ALGOVIZ_TOPIC("mathematics/shamir-secret-sharing", run);
