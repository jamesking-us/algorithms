// Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it.
#include "algoviz/topic.h"

enum { Q = 0, R = 1, X = 2, Y = 3 };  // the columns of the table

// The greatest common divisor g of a and b, with coefficients that make it: a·x + b·y = g.
typedef struct {
  int g, x, y;
} Bezout;

// How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.
static int count_divisions(int a, int b) {
  int count = 0;
  while (b != 0) {
    const int remainder = a % b;
    a = b;
    b = remainder;
    count++;
  }
  return count;
}

// Return g, x and y where g is the greatest common divisor of a and b, and a·x + b·y = g.
// Neither number may be negative, and both must be below 2^30.
static Bezout extended_gcd(int a, int b, AvTracer *t) {
  const int rows = count_divisions(a, b) + 2;
  const char **row_labels = AV_NEW(const char *, rows);
  for (int i = 0; i < rows; i++) {
    row_labels[i] = av_format("%d", i);
  }
  AvGrid *table = av_table(t, "table", row_labels, rows, ((const char *[]){"q", "r", "x", "y"}), 4);
  // Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
  int old_r = a, old_x = 1, old_y = 0;
  av_grid_set(table, 0, R, old_r);
  av_grid_set(table, 0, X, old_x);
  av_grid_set(table, 0, Y, old_y);
  int r = b, x = 0, y = 1;
  av_grid_set(table, 1, R, r);
  av_grid_set(table, 1, X, x);
  av_grid_set(table, 1, Y, y);

  int i = 1;  // the row that holds r, x and y
  while (r != 0) {
    const int q = old_r / r;
    // The next row is the row before, minus q times this row. The equation stays true.
    int next = old_r - q * r;
    old_r = r;
    r = next;
    next = old_x - q * x;
    old_x = x;
    x = next;
    next = old_y - q * y;
    old_y = y;
    y = next;
    i++;
    av_grid_set(table, i, Q, q);
    av_grid_set(table, i, R, r);
    av_grid_set(table, i, X, x);
    av_grid_set(table, i, Y, y);
  }

  // The last row whose remainder is not zero holds the answer.
  av_grid_mark(table, i - 1, R, "path");
  av_grid_mark(table, i - 1, X, "path");
  av_grid_mark(table, i - 1, Y, "path");
  av_notef(t, "%d × %d + %d × %d = %d", a, old_x, b, old_y, old_r);
  return (Bezout){old_r, old_x, old_y};
}

// Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or -1 if there is none.
static int modular_inverse(int a, int modulus, AvTracer *t) {
  const Bezout found = extended_gcd(modulus, a, t);
  if (found.g != 1) {
    av_notef(t, "%d and %d share the factor %d, so %d has no inverse modulo %d", a, modulus, found.g, a, modulus);
    return -1;
  }
  // modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
  const int inverse = (found.y % modulus + modulus) % modulus;  // y may be negative: bring it into 0 to modulus - 1
  av_set(t, "inverse", av_int(inverse));
  av_notef(t, "%d × %d leaves 1 when divided by %d: %d is the inverse of %d modulo %d", a, inverse, modulus, inverse, a,
           modulus);
  return inverse;
}

static void run(const AvJson *input, AvTracer *t) {
  const int a = (int)av_get_int(input, "a");
  if (av_has(input, "modulus")) {
    modular_inverse(a, (int)av_get_int(input, "modulus"), t);
  } else {
    extended_gcd(a, (int)av_get_int(input, "b"), t);
  }
}

ALGOVIZ_TOPIC("mathematics/extended-euclid", run);
