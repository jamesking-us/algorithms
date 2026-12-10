// Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
// rational approximations of x.
//
// Each term is the whole part of what is left, and the next step expands one over the fractional part.
// For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
// one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
// come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
#include <array>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Column { TOP, BOTTOM, A, P, Q, VALUE, ERROR };  // the columns of the table

// The square root by Newton's iteration.
//
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// The largest whole number whose square is at most n.
int whole_root(int n) {
  int s = 0;
  while (1LL * (s + 1) * (s + 1) <= n) {
    s++;
  }
  return s;
}

using Convergents = std::vector<std::array<long long, 2>>;

// Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q.
void add_convergent(TracedGrid& table, TracedPlot& chart, int k, int a, Convergents& convergents, double x) {
  const auto [p_before, q_before] = convergents[convergents.size() - 1];
  const auto [p_two, q_two] = convergents[convergents.size() - 2];
  const long long p = a * p_before + p_two;
  const long long q = a * q_before + q_two;
  convergents.push_back({p, q});
  table.set(k, A, a);
  table.set(k, P, static_cast<int>(p));
  table.set(k, Q, static_cast<int>(q));
  const double value = static_cast<double>(p) / static_cast<double>(q);
  table.set_real(k, VALUE, value);
  chart.add("p/q", k, value);
  table.set_real(k, ERROR, value - x);  // the sign alternates: below x, above, below, ...
  if (value == x) {
    table.mark(k, VALUE, "path");
  }
}

// Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients.
std::vector<int> expand_fraction(int numerator, int denominator, TracedGrid& table, TracedPlot& chart, Tracer& t) {
  const double x = static_cast<double>(numerator) / static_cast<double>(denominator);
  Convergents convergents = {{0, 1}, {1, 0}};  // p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
  std::vector<int> terms;
  int top = numerator;
  int bottom = denominator;
  int k = 0;
  while (bottom != 0) {
    table.set(k, TOP, top);
    table.set(k, BOTTOM, bottom);
    const int a = top / bottom;  // the whole part of top/bottom
    terms.push_back(a);
    add_convergent(table, chart, k, a, convergents, x);
    const int rest = top - a * bottom;  // one over the fractional part: bottom/(top mod bottom)
    top = bottom;
    bottom = rest;
    k++;
  }
  t.note("The remainder is 0 after " + std::to_string(k) +
         " terms: a fraction has a finite expansion, and its last convergent is the fraction in lowest terms");
  return terms;
}

// Return the first count terms of (p0 + √d)/q0.
//
// d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
// reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
std::vector<int> expand_quadratic(int p0, int d, int q0, int count, TracedGrid& table, TracedPlot& chart,
                                  Tracer& t) {
  const double x = (p0 + square_root(d)) / q0;
  const int s = whole_root(d);
  Convergents convergents = {{0, 1}, {1, 0}};
  std::vector<int> terms;
  int p = p0;
  int q = q0;
  for (int k = 0; k < count; k++) {
    table.set(k, TOP, p);
    table.set(k, BOTTOM, q);
    const int a = (p + s) / q;  // the whole part of (p + √d)/q, since √d lies between s and s + 1
    terms.push_back(a);
    add_convergent(table, chart, k, a, convergents, x);
    // (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
    p = a * q - p;
    q = (d - p * p) / q;
  }
  t.note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem");
  return terms;
}

// How many terms a fraction has, so that the table has a row for each.
int count_terms(int numerator, int denominator) {
  int count = 0;
  while (denominator != 0) {
    const int rest = numerator % denominator;
    numerator = denominator;
    denominator = rest;
    count++;
  }
  return count;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Exactly x");
  TracedPlot chart = t.plot("convergents", {"p/q", "x"}, "k", "value");
  const bool fraction = input.contains("numerator");
  double x = 0.0;
  int rows = 0;
  std::string top;
  std::string bottom;
  if (fraction) {
    x = static_cast<double>(input["numerator"].as_int()) / static_cast<double>(input["denominator"].as_int());
    rows = count_terms(static_cast<int>(input["numerator"].as_int()), static_cast<int>(input["denominator"].as_int()));
    top = "dividend";
    bottom = "divisor";
  } else {
    x = (static_cast<double>(input["P"].as_int()) + square_root(static_cast<double>(input["D"].as_int()))) /
        static_cast<double>(input["Q"].as_int());
    rows = static_cast<int>(input["terms"].as_int());
    top = "P";
    bottom = "Q";
  }
  t.set("x", x);
  chart.add("x", 0, x);
  chart.add("x", rows - 1, x);
  std::vector<std::string> labels;
  for (int k = 0; k < rows; k++) {
    labels.push_back(std::to_string(k));
  }
  TracedGrid table = t.table("expansion", labels, {top, bottom, "a", "p", "q", "p/q", "p/q - x"});
  if (fraction) {
    expand_fraction(static_cast<int>(input["numerator"].as_int()), static_cast<int>(input["denominator"].as_int()),
                    table, chart, t);
  } else {
    expand_quadratic(static_cast<int>(input["P"].as_int()), static_cast<int>(input["D"].as_int()),
                     static_cast<int>(input["Q"].as_int()), rows, table, chart, t);
  }
}

ALGOVIZ_TOPIC("mathematics/continued-fractions", run)

}  // namespace
