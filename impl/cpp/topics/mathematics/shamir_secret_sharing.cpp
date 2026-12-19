// Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
// degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
// at x = 0, while k - 1 shares fit every possible secret equally well.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Column { X, Y, NUMERATOR, DENOMINATOR, INVERSE, TERM };  // columns of the interpolation table

// The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p.
int inverse(int a, int p) {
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
int check_value(int secret) {
  std::uint32_t h = 2166136261u;
  for (char ch : std::to_string(secret)) {
    h ^= static_cast<std::uint32_t>(ch);
    h *= 16777619u;
  }
  return static_cast<int>(h & 0xFFFFu);
}

std::string hex4(int value) {
  char text[8];
  std::snprintf(text, sizeof text, "%04x", value);
  return text;
}

// The polynomial's value at x, by Horner's rule, modulo p.
int evaluate(const std::vector<int>& coefficients, int x, int p) {
  int value = 0;
  for (auto c = coefficients.rbegin(); c != coefficients.rend(); ++c) value = (value * x + *c) % p;
  return value;
}

// The value at `at` of the one polynomial of degree below xs.size() through the points, by Lagrange's formula:
// the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
// With a table, each point's working is shown in its row.
int interpolate(const std::vector<int>& xs, const std::vector<int>& ys, int at, int p, TracedGrid* work) {
  int total = 0;
  for (int j = 0; j < static_cast<int>(xs.size()); j++) {
    int numerator = 1;
    int denominator = 1;
    for (int m = 0; m < static_cast<int>(xs.size()); m++) {
      if (m != j) {
        numerator = numerator * ((at - xs[m] + p) % p) % p;
        denominator = denominator * ((xs[j] - xs[m] + p) % p) % p;
      }
    }
    const int inv = inverse(denominator, p);
    const int term = ys[j] * numerator % p * inv % p;
    if (work != nullptr) {
      work->set(j, NUMERATOR, numerator);
      work->set(j, DENOMINATOR, denominator);
      work->set(j, INVERSE, inv);
      work->set(j, TERM, term);
    }
    total = (total + term) % p;
  }
  return total;
}

// Choose the polynomial and hand out shares 1 to n. Returns the shares table.
TracedGrid deal(int secret, int k, int n, int p, Prng& prng, Tracer& t) {
  std::vector<int> coefficients = {secret};
  for (int j = 1; j < k; j++) coefficients.push_back(prng.next_int(p));
  std::vector<std::string> names;
  for (int j = 0; j < k; j++) names.push_back("a" + std::to_string(j));
  t.labelled_array("coefficients", coefficients, names);
  std::vector<std::string> columns;
  for (int x = 1; x <= n; x++) columns.push_back("x=" + std::to_string(x));
  TracedGrid shares = t.table("shares", {"dealt", "received"}, columns);
  for (int x = 1; x <= n; x++) shares.set(0, x - 1, evaluate(coefficients, x, p));
  return shares;
}

// With one share too few, try every candidate secret: each gives a different polynomial through the shares,
// so each implies a different value for a share nobody has shown. All are equally possible.
int guess(const std::vector<int>& xs, const std::vector<int>& ys, int n, int p, Tracer& t) {
  int unseen = 1;  // the first share not shown
  while (unseen < n && std::find(xs.begin(), xs.end(), unseen) != xs.end()) unseen++;
  t.note("Only " + std::to_string(xs.size()) +
         " shares. Try each possible secret s: the polynomial through (0, s) and the shares exists for every s. "
         "Below, the value it gives share " + std::to_string(unseen));
  std::vector<std::string> labels;
  for (int s = 0; s < p; s++) labels.push_back(std::to_string(s));
  TracedArray implied = t.labelled_array("share " + std::to_string(unseen) + " for each guess", std::vector<int>(p, 0), labels);
  for (int s = 0; s < p; s++) {
    std::vector<int> with_x = {0};
    with_x.insert(with_x.end(), xs.begin(), xs.end());
    std::vector<int> with_y = {s};
    with_y.insert(with_y.end(), ys.begin(), ys.end());
    implied.set(s, interpolate(with_x, with_y, unseen, p, nullptr));
  }
  t.note("Every guess fits, and each gives share " + std::to_string(unseen) + " a different value: the " +
         std::to_string(xs.size()) + " shares say nothing at all about the secret");
  return -1;
}

// Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
// or -1 if too few shares were used.
int shamir(const Json& input, Tracer& t) {
  const int p = static_cast<int>(input["prime"].as_int());
  const int k = static_cast<int>(input["k"].as_int());
  const int n = static_cast<int>(input["n"].as_int());
  const int secret = static_cast<int>(input["secret"].as_int());
  t.set("modulus", p);
  t.note("The secret, " + std::to_string(secret) + ", is a0, the constant term of a polynomial of degree " +
         std::to_string(k - 1) + " whose other coefficients are random. Share x is the polynomial's value at x, for x = 1 to " +
         std::to_string(n));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  TracedGrid shares = deal(secret, k, n, p, prng, t);
  const int check = check_value(secret);
  t.set("check value", hex4(check));
  const std::vector<int> use = input["use"].as_int_vector();
  std::vector<int> xs;
  std::vector<int> ys;
  for (int x : use) {
    int y = shares.value(0, x - 1);
    for (const Json& bad : input["corrupt"].as_array()) {
      if (bad[0].as_int() == x) y = static_cast<int>(bad[1].as_int());
    }
    shares.set(1, x - 1, y);
    if (y != shares.value(0, x - 1)) shares.mark(1, x - 1, "target");
    xs.push_back(x);
    ys.push_back(y);
  }
  if (static_cast<int>(use.size()) < k) return guess(xs, ys, n, p, t);
  std::vector<std::string> rows;
  for (int j = 0; j < k; j++) rows.push_back("share x=" + std::to_string(xs[j]));
  TracedGrid work = t.table("interpolation", rows, {"x", "y", "numerator", "denominator", "inverse", "term"});
  t.note("Any " + std::to_string(k) + " shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0");
  for (int j = 0; j < k; j++) {
    work.set(j, X, xs[j]);
    work.set(j, Y, ys[j]);
  }
  xs.resize(k);
  ys.resize(k);
  const int rebuilt = interpolate(xs, ys, 0, p, &work);
  t.set("rebuilt secret", rebuilt);
  if (check_value(rebuilt) == check) {
    t.note("The rebuilt secret is " + std::to_string(rebuilt) + ", and its fingerprint matches the check value " + hex4(check));
  } else {
    t.note("The rebuilt secret is " + std::to_string(rebuilt) + ", but its fingerprint is " + hex4(check_value(rebuilt)) +
           ", not the published " + hex4(check) + ": some share is wrong. Interpolation alone cannot tell which");
  }
  return rebuilt;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Corrupted");
  shamir(input, t);
}

ALGOVIZ_TOPIC("mathematics/shamir-secret-sharing", run)

}  // namespace
