// Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
// degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
// of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
// interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.
#include <stdbool.h>
#include <string.h>

#include "algoviz/topic.h"

enum { SENT, RECEIVED, DECODED };                                     // rows of the symbols table
enum { COL_X, COL_Y, COL_NUMERATOR, COL_DENOMINATOR, COL_INVERSE, COL_TERM };  // columns of the interpolation table
typedef enum { STATUS_OK, STATUS_TOO_FEW, STATUS_INCONSISTENT } Status;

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

static bool contains(const int *values, int n, int x) {
  for (int i = 0; i < n; i++) {
    if (values[i] == x) return true;
  }
  return false;
}

static const char **numbered(const char *prefix, int from, int count) {
  const char **labels = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) labels[i] = av_format("%s%d", prefix, from + i);
  return labels;
}

// One block of n symbols modulo p, of which the first k are the data.
typedef struct {
  int p;
  int k;
  int n;
  AvTracer *t;
  AvGrid *symbols;
  AvGrid *work;
  int *xs;  // the k points the polynomial is being drawn through
  int *ys;
} ReedSolomon;

static ReedSolomon reed_solomon_new(int p, int k, int n, AvTracer *t) {
  ReedSolomon code = {p, k, n, t, NULL, NULL, AV_NEW(int, k), AV_NEW(int, k)};
  code.symbols = av_table(t, "symbols", ((const char *[]){"sent", "received", "decoded"}), 3, numbered("x=", 0, n), n);
  code.work = av_table(t, "interpolation", numbered("point ", 1, k), k,
                       ((const char *[]){"x", "y", "numerator", "denominator", "inverse", "term"}), 6);
  return code;
}

// Take the symbols of `row` at the k positions `xs` as the points that fix the polynomial.
static void use_points(ReedSolomon *code, int row, const int *xs) {
  for (int j = 0; j < code->k; j++) {
    const int x = xs[j];
    const int y = av_grid_get(code->symbols, row, x);
    code->xs[j] = x;
    code->ys[j] = y;
    av_grid_set(code->work, j, COL_X, x);
    av_grid_set(code->work, j, COL_Y, y);
  }
}

// The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula:
// the sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.
static int evaluate(ReedSolomon *code, int x) {
  const int p = code->p;
  int total = 0;
  for (int j = 0; j < code->k; j++) {
    int numerator = 1;
    int denominator = 1;
    for (int m = 0; m < code->k; m++) {
      if (m != j) {
        numerator = numerator * ((x - code->xs[m] + p) % p) % p;
        denominator = denominator * ((code->xs[j] - code->xs[m] + p) % p) % p;
      }
    }
    const int inv = inverse(denominator, p);
    const int term = code->ys[j] * numerator % p * inv % p;
    av_grid_set(code->work, j, COL_NUMERATOR, numerator);
    av_grid_set(code->work, j, COL_DENOMINATOR, denominator);
    av_grid_set(code->work, j, COL_INVERSE, inv);
    av_grid_set(code->work, j, COL_TERM, term);
    total = (total + term) % p;
  }
  return total;
}

// The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1.
static int *encode(ReedSolomon *code, const int *data) {
  for (int x = 0; x < code->k; x++) {
    av_grid_set(code->symbols, SENT, x, data[x]);
  }
  int *first = AV_NEW(int, code->k);
  for (int x = 0; x < code->k; x++) first[x] = x;
  use_points(code, SENT, first);
  for (int x = code->k; x < code->n; x++) {
    const int value = evaluate(code, x);
    av_grid_set(code->symbols, SENT, x, value);
  }
  int *sent = AV_NEW(int, code->n);
  for (int x = 0; x < code->n; x++) sent[x] = av_grid_value(code->symbols, SENT, x);
  return sent;
}

// Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced.
static void transmit(ReedSolomon *code, const int *erased, int nerased, const int *corrupted, int ncorrupted) {
  for (int x = 0; x < code->n; x++) {
    if (contains(erased, nerased, x)) {
      av_grid_set_text(code->symbols, RECEIVED, x, "?");
      av_grid_mark(code->symbols, RECEIVED, x, "frontier");
    } else {
      av_grid_set(code->symbols, RECEIVED, x, av_grid_value(code->symbols, SENT, x));
    }
  }
  for (int i = 0; i < ncorrupted; i++) {
    const int x = corrupted[2 * i];
    const int value = corrupted[2 * i + 1];
    av_grid_set(code->symbols, RECEIVED, x, value);
    av_grid_mark(code->symbols, RECEIVED, x, "target");
  }
}

// Rebuild the data from the symbols that arrived, into data. The data is not filled when too few symbols
// arrived, and not to be trusted when the symbols are inconsistent.
static Status decode(ReedSolomon *code, const int *erased, int nerased, int *data) {
  const int k = code->k;
  AvInts survivors = {0};
  for (int x = 0; x < code->n; x++) {
    if (!contains(erased, nerased, x)) av_push(&survivors, x);
  }
  const int arrived = survivors.len;
  if (arrived < k) {
    av_notef(code->t,
             "Only %d symbols arrived, and %d are needed. Through %d points there are many polynomials of degree "
             "below %d: the data cannot be recovered",
             arrived, k, arrived, k);
    return STATUS_TOO_FEW;
  }
  const int *used = survivors.items;
  use_points(code, RECEIVED, used);
  for (int x = 0; x < k; x++) {
    int at = -1;
    for (int i = 0; i < k; i++) {
      if (used[i] == x) {
        at = i;
        break;
      }
    }
    if (at >= 0) {
      av_grid_set(code->symbols, DECODED, x, code->ys[at]);
    } else {
      const int value = evaluate(code, x);
      av_grid_set(code->symbols, DECODED, x, value);
      av_grid_mark(code->symbols, DECODED, x, "done");
    }
  }
  // Every further symbol that arrived must lie on the same polynomial.
  bool consistent = true;
  for (int i = k; i < survivors.len; i++) {
    const int x = survivors.items[i];
    const int value = evaluate(code, x);
    av_grid_set(code->symbols, DECODED, x, value);
    const int received = av_grid_get(code->symbols, RECEIVED, x);
    if (value == received) {
      av_grid_mark(code->symbols, DECODED, x, "visited");
    } else {
      av_grid_mark(code->symbols, DECODED, x, "path");
      consistent = false;
    }
  }
  for (int x = 0; x < k; x++) data[x] = av_grid_value(code->symbols, DECODED, x);
  if (!consistent) {
    av_notef(code->t,
             "The symbols that arrived do not lie on one polynomial of degree below %d: at least one is wrong. "
             "Finding which one takes more machinery than interpolation",
             k);
    return STATUS_INCONSISTENT;
  }
  return STATUS_OK;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Erased");
  av_legend(t, "target", "Corrupted in transit");
  av_legend(t, "done", "Recovered");
  av_legend(t, "visited", "Spare symbol agrees");
  av_legend(t, "path", "Spare symbol disagrees");
  const int *data = av_as_ints(av_get(input, "data"));
  const int *erased = av_as_ints(av_get(input, "erased"));
  const int nerased = av_len(av_get(input, "erased"));
  const AvJson *pairs = av_get(input, "corrupted");
  const int ncorrupted = av_len(pairs);
  int *corrupted = AV_NEW(int, 2 * ncorrupted + 1);
  for (int i = 0; i < ncorrupted; i++) {
    corrupted[2 * i] = (int)av_at_int(av_at(pairs, i), 0);
    corrupted[2 * i + 1] = (int)av_at_int(av_at(pairs, i), 1);
  }
  const int p = (int)av_get_int(input, "prime");
  const int n = (int)av_get_int(input, "n");
  const int k = av_len(av_get(input, "data"));
  ReedSolomon code = reed_solomon_new(p, k, n, t);
  av_set(t, "modulus", av_int(p));
  av_notef(t, "The %d data symbols are the polynomial's values at x = 0 to %d. Interpolate to get its values at x = %d to %d",
           k, k - 1, k, n - 1);
  encode(&code, data);
  transmit(&code, erased, nerased, corrupted, ncorrupted);
  if (nerased <= n - k) {
    av_notef(t, "Draw the polynomial through the first %d symbols that arrived, and read off the rest", k);
  }
  int *decoded = AV_NEW(int, k + 1);
  const Status status = decode(&code, erased, nerased, decoded);
  if (status == STATUS_OK) {
    if (memcmp(decoded, data, sizeof(int) * (size_t)k) != 0) {
      av_note(t, "Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice");
    } else if (nerased == n - k) {
      av_note(t, "The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed");
    } else {
      av_note(t, "The data is recovered, and every spare symbol agrees with the polynomial");
    }
  }
}

ALGOVIZ_TOPIC("mathematics/reed-solomon-code", run);
