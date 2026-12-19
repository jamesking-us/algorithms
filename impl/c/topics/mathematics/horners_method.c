// Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.
//
// Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
// repeatedly multiply by x and add the next one. The running values are also the coefficients of the
// quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.
#include "algoviz/topic.h"

// Return p(c). coefficients holds the polynomial's coefficients, the highest power first.
//
// Row 0 of the division table receives each running value times c, carried to the next column;
// row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
// and the last is the remainder, p(c).
static int horner(AvArray *coefficients, int c, AvGrid *division, AvTracer *t) {
  int running = 0;
  int multiplications = 0;
  for (int i = 0; i < av_array_size(coefficients); i++) {
    av_array_pointer(coefficients, "next", i);
    const int carried = running * c;
    if (i > 0) {
      multiplications++;
      av_grid_set(division, 0, i, carried);
    }
    running = carried + av_array_get(coefficients, i);
    av_grid_set(division, 1, i, running);
    av_array_mark(coefficients, i, "done");
    av_set(t, "value", av_int(running));
    av_set(t, "multiplications", av_int(multiplications));
  }
  av_array_pointer(coefficients, "next", -1);
  return running;
}

// x − c as text: "x − 3", or "x + 2" when c is −2.
static const char *divisor(int c) { return c >= 0 ? av_format("x − %d", c) : av_format("x + %d", -c); }

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "coefficients");
  const int *values = av_as_ints(list);
  const int c = (int)av_get_int(input, "x");
  const int n = av_len(list);
  const char **powers = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) {
    const int power = n - 1 - i;
    powers[i] = power == 0 ? "1" : power == 1 ? "x" : av_format("x^%d", power);
  }
  AvArray *coefficients = av_array(t, "coefficients", values, n);
  AvGrid *division =
      av_table(t, "division", ((const char *[]){av_format("carried × %d", c), "running value"}), 2, powers, n);
  av_set(t, "x", av_int(c));
  const int result = horner(coefficients, c, division, t);
  for (int i = 0; i < n - 1; i++) {
    av_grid_mark(division, 1, i, "path");
  }
  av_grid_mark(division, 1, n - 1, "target");
  if (result == 0) {
    av_notef(t, "p(%d) = 0, so %s divides p exactly: the other running values are the quotient's coefficients", c,
             divisor(c));
  } else {
    av_notef(t, "p(%d) = %d. It is also the remainder when p is divided by %s; the other running values are the quotient",
             c, result, divisor(c));
  }
}

ALGOVIZ_TOPIC("mathematics/horners-method", run);
