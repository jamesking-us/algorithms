// Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring.
#include "algoviz/topic.h"

// The bits of n as they are written in binary: the most significant first.
static AvInts binary_digits(int n) {
  AvInts digits = {0};
  av_push(&digits, n % 2);
  n /= 2;
  while (n > 0) {
    av_push(&digits, n % 2);
    n /= 2;
  }
  for (int lo = 0, hi = digits.len - 1; lo < hi; lo++, hi--) {
    int swap = digits.items[lo];
    digits.items[lo] = digits.items[hi];
    digits.items[hi] = swap;
  }
  return digits;
}

// Write a × b into product, which may be a or b itself: every entry is worked out before any is written.
// With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
static void multiply(AvGrid *a, AvGrid *b, AvGrid *product, int64_t modulus) {
  int64_t entries[2][2] = {{0, 0}, {0, 0}};
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      int64_t total = 0;
      for (int k = 0; k < 2; k++) {  // row i of a times column j of b
        const int64_t left = av_grid_get(a, i, k);
        const int64_t right = av_grid_get(b, k, j);
        total += left * right;
      }
      entries[i][j] = modulus > 0 ? total % modulus : total;
    }
  }
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      av_grid_set(product, i, j, (int)entries[i][j]);
    }
  }
}

// Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.
// [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
// moves the pair (F(k + 1), F(k)) one step along.
static int fibonacci(int n, int modulus, AvTracer *t) {
  const char *labels[] = {"0", "1"};
  AvGrid *result = av_table(t, "result", labels, 2, labels, 2);
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      av_grid_set(result, i, j, i == j ? 1 : 0);  // the identity: the matrix to the power 0
    }
  }
  AvGrid *power = av_table(t, "power", labels, 2, labels, 2);
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      av_grid_set(power, i, j, i == 1 && j == 1 ? 0 : 1);  // the matrix to the power 1, then 2, 4, 8, ...
    }
  }
  const AvInts digits = binary_digits(n);
  const int count = digits.len;
  const char **places = AV_NEW(const char *, count);  // the bit under k is worth 2^k
  for (int k = count - 1; k >= 0; k--) {
    places[count - 1 - k] = av_format("%d", k);
  }
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  av_json_push(values, av_int_list(digits.items, count));
  av_json_put(spec, "row_labels", av_str_list(((const char *[]){"n"}), 1));
  av_json_put(spec, "col_labels", av_str_list(places, count));
  AvGrid *bits = av_grid(t, "bits of n", spec);
  for (int i = count - 1; i >= 0; i--) {  // from the least significant bit
    if (av_grid_get(bits, 0, i) == 1) {
      multiply(result, power, result, modulus);  // this power of two is part of n
      av_grid_mark(bits, 0, i, "path");
    }
    if (i > 0) {  // after the last bit, another square would never be used
      multiply(power, power, power, modulus);
      av_set(t, "power of the matrix", av_int((int64_t)1 << (count - i)));
    }
  }
  const int answer = av_grid_get(result, 0, 1);
  av_grid_mark(result, 0, 1, "path");
  av_set(t, "F(n)", av_int(answer));
  if (modulus > 0) {
    av_notef(t, "F(%d) leaves %d when divided by %d", n, answer, modulus);
  } else {
    av_notef(t, "F(%d) = %d", n, answer);
  }
  return answer;
}

static void run(const AvJson *input, AvTracer *t) {
  const int modulus = av_has(input, "modulus") ? (int)av_get_int(input, "modulus") : 0;
  fibonacci((int)av_get_int(input, "n"), modulus, t);
}

ALGOVIZ_TOPIC("mathematics/matrix-exponentiation", run);
