// Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
// rational approximations of x.
//
// Each term is the whole part of what is left, and the next step expands one over the fractional part.
// For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
// one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
// come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
#include <stdbool.h>

#include "algoviz/topic.h"

enum { TOP, BOTTOM, A, P, Q, VALUE, ERROR };  // the columns of the table

// The square root by Newton's iteration.
//
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// The largest whole number whose square is at most n.
static int whole_root(int n) {
  int s = 0;
  while (1LL * (s + 1) * (s + 1) <= n) {
    s++;
  }
  return s;
}

typedef struct {
  long long p;
  long long q;
} Convergent;
typedef AV_VEC(Convergent) Convergents;

// Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q.
static void add_convergent(AvGrid *table, AvPlot *chart, int k, int a, Convergents *convergents, double x) {
  const Convergent before = convergents->items[convergents->len - 1];
  const Convergent two = convergents->items[convergents->len - 2];
  const long long p = a * before.p + two.p;
  const long long q = a * before.q + two.q;
  av_push(convergents, (Convergent){p, q});
  av_grid_set(table, k, A, a);
  av_grid_set(table, k, P, (int)p);
  av_grid_set(table, k, Q, (int)q);
  const double value = (double)p / (double)q;
  av_grid_set_real(table, k, VALUE, value);
  av_plot_add(chart, "p/q", k, value);
  av_grid_set_real(table, k, ERROR, value - x);  // the sign alternates: below x, above, below, ...
  if (value == x) {
    av_grid_mark(table, k, VALUE, "path");
  }
}

// The two convergents p_(−2)/q_(−2) = 0/1 and p_(−1)/q_(−1) = 1/0, which start the recurrence.
static Convergents start_convergents(void) {
  Convergents convergents = {0};
  av_push(&convergents, (Convergent){0, 1});
  av_push(&convergents, (Convergent){1, 0});
  return convergents;
}

// Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients.
static AvInts expand_fraction(int numerator, int denominator, AvGrid *table, AvPlot *chart, AvTracer *t) {
  const double x = (double)numerator / (double)denominator;
  Convergents convergents = start_convergents();
  AvInts terms = {0};
  int top = numerator;
  int bottom = denominator;
  int k = 0;
  while (bottom != 0) {
    av_grid_set(table, k, TOP, top);
    av_grid_set(table, k, BOTTOM, bottom);
    const int a = top / bottom;  // the whole part of top/bottom
    av_push(&terms, a);
    add_convergent(table, chart, k, a, &convergents, x);
    const int rest = top - a * bottom;  // one over the fractional part: bottom/(top mod bottom)
    top = bottom;
    bottom = rest;
    k++;
  }
  av_notef(t,
           "The remainder is 0 after %d terms: a fraction has a finite expansion, and its last convergent is the "
           "fraction in lowest terms",
           k);
  return terms;
}

// Return the first count terms of (p0 + √d)/q0.
//
// d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
// reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
static AvInts expand_quadratic(int p0, int d, int q0, int count, AvGrid *table, AvPlot *chart, AvTracer *t) {
  const double x = (p0 + square_root(d)) / q0;
  const int s = whole_root(d);
  Convergents convergents = start_convergents();
  AvInts terms = {0};
  int p = p0;
  int q = q0;
  for (int k = 0; k < count; k++) {
    av_grid_set(table, k, TOP, p);
    av_grid_set(table, k, BOTTOM, q);
    const int a = (p + s) / q;  // the whole part of (p + √d)/q, since √d lies between s and s + 1
    av_push(&terms, a);
    add_convergent(table, chart, k, a, &convergents, x);
    // (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
    p = a * q - p;
    q = (d - p * p) / q;
  }
  av_note(t, "The terms of a quadratic irrational repeat for ever: Lagrange's theorem");
  return terms;
}

// How many terms a fraction has, so that the table has a row for each.
static int count_terms(int numerator, int denominator) {
  int count = 0;
  while (denominator != 0) {
    const int rest = numerator % denominator;
    numerator = denominator;
    denominator = rest;
    count++;
  }
  return count;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Exactly x");
  AvPlot *chart = av_plot(t, "convergents", ((const char *[]){"p/q", "x"}), 2, "k", "value");
  const bool fraction = av_has(input, "numerator");
  double x = 0.0;
  int rows = 0;
  const char *top;
  const char *bottom;
  if (fraction) {
    x = (double)av_get_int(input, "numerator") / (double)av_get_int(input, "denominator");
    rows = count_terms((int)av_get_int(input, "numerator"), (int)av_get_int(input, "denominator"));
    top = "dividend";
    bottom = "divisor";
  } else {
    x = ((double)av_get_int(input, "P") + square_root((double)av_get_int(input, "D"))) /
        (double)av_get_int(input, "Q");
    rows = (int)av_get_int(input, "terms");
    top = "P";
    bottom = "Q";
  }
  av_set(t, "x", av_real(x));
  av_plot_add(chart, "x", 0, x);
  av_plot_add(chart, "x", rows - 1, x);
  const char **labels = AV_NEW(const char *, rows);
  for (int k = 0; k < rows; k++) {
    labels[k] = av_format("%d", k);
  }
  AvGrid *table = av_table(t, "expansion", labels, rows, ((const char *[]){top, bottom, "a", "p", "q", "p/q", "p/q - x"}),
                           7);
  if (fraction) {
    expand_fraction((int)av_get_int(input, "numerator"), (int)av_get_int(input, "denominator"), table, chart, t);
  } else {
    expand_quadratic((int)av_get_int(input, "P"), (int)av_get_int(input, "D"), (int)av_get_int(input, "Q"), rows,
                     table, chart, t);
  }
}

ALGOVIZ_TOPIC("mathematics/continued-fractions", run);
