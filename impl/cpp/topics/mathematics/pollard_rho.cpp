// Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int X = 0, Y = 1, GAP = 2, GCD = 3, X_MOD = 4, Y_MOD = 5;  // the columns of each attempt's table
const int MOST_ATTEMPTS = 20;

int gcd(int a, int b) {
  while (b != 0) {
    const int r = a % b;
    a = b;
    b = r;
  }
  return a;
}

// The next number in the sequence. n is below 2^31, so x·x is below 2^62.
int step(int x, int c, int n) {
  return static_cast<int>((static_cast<std::int64_t>(x) * x + c) % n);
}

// How many steps the attempt with this c takes, so that its table has a row for each.
int count_steps(int n, int c, int start) {
  int x = start, y = start;
  int d = 1;
  int steps = 0;
  while (d == 1) {
    x = step(x, c, n);
    y = step(step(y, c, n), c, n);
    d = gcd(std::abs(x - y), n);
    steps++;
  }
  return steps;
}

// Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails.
int attempt(int n, int c, int start, Tracer& t) {
  const int rows = count_steps(n, c, start) + 1;
  std::vector<std::string> row_labels;
  for (int i = 0; i < rows; i++) {
    row_labels.push_back(std::to_string(i));
  }
  TracedGrid table = t.table("c = " + std::to_string(c), row_labels,
                             {"x", "y", "|x − y|", "gcd", "x mod p", "y mod p"});
  int x = start, y = start;  // the tortoise x moves one step at a time, the hare y two
  table.set(0, X, x);
  table.set(0, Y, y);
  int d = 1;
  int i = 0;
  while (d == 1) {
    x = step(x, c, n);
    y = step(step(y, c, n), c, n);
    i++;
    table.set(i, X, x);
    table.set(i, Y, y);
    const int gap = std::abs(x - y);
    table.set(i, GAP, gap);
    // Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
    // have met modulo p, p divides their gap, and the greatest common divisor gives it away.
    d = gcd(gap, n);
    table.set(i, GCD, d);
  }
  if (d == n) {
    table.mark(i, GCD, "rejected");
    t.note("x and y met modulo n itself, so the gcd is " + std::to_string(n) +
           ": no factor this time. Try again with c = " + std::to_string(c + 1));
    return d;
  }
  table.mark(i, GCD, "path");
  t.note(std::to_string(d) + " divides " + std::to_string(n) + ". Modulo " + std::to_string(d) +
         ", the two sequences had already met while x and y were still different");
  for (int row = 0; row < rows; row++) {
    table.set(row, X_MOD, table.value(row, X) % d);
    table.set(row, Y_MOD, table.value(row, Y) % d);
  }
  table.mark(i, X_MOD, "path");
  table.mark(i, Y_MOD, "path");
  return d;
}

// Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31.
int pollard_rho(int n, int start, Tracer& t) {
  for (int c = 1; c <= MOST_ATTEMPTS; c++) {
    t.set("c", c);
    const int d = attempt(n, c, start, t);
    if (d != n) {
      t.note(std::to_string(n) + " = " + std::to_string(d) + " × " + std::to_string(n / d));
      return d;
    }
  }
  return n;
}

void run(const Json& input, Tracer& t) {
  pollard_rho(static_cast<int>(input["n"].as_int()), static_cast<int>(input["start"].as_int()), t);
}

ALGOVIZ_TOPIC("mathematics/pollard-rho", run)

}  // namespace
