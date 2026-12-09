// Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.
//
// Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
// repeatedly multiply by x and add the next one. The running values are also the coefficients of the
// quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return p(c). coefficients holds the polynomial's coefficients, the highest power first.
//
// Row 0 of the division table receives each running value times c, carried to the next column;
// row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
// and the last is the remainder, p(c).
int horner(TracedArray& coefficients, int c, TracedGrid& division, Tracer& t) {
  int running = 0;
  int multiplications = 0;
  for (int i = 0; i < coefficients.size(); i++) {
    coefficients.pointer("next", i);
    const int carried = running * c;
    if (i > 0) {
      multiplications++;
      division.set(0, i, carried);
    }
    running = carried + coefficients.get(i);
    division.set(1, i, running);
    coefficients.mark(i, "done");
    t.set("value", running);
    t.set("multiplications", multiplications);
  }
  coefficients.pointer("next", -1);
  return running;
}

// x − c as text: "x − 3", or "x + 2" when c is −2.
std::string divisor(int c) { return c >= 0 ? "x − " + std::to_string(c) : "x + " + std::to_string(-c); }

void run(const Json& input, Tracer& t) {
  const std::vector<int> values = input["coefficients"].as_int_vector();
  const int c = static_cast<int>(input["x"].as_int());
  const int n = static_cast<int>(values.size());
  std::vector<std::string> powers;
  for (int i = 0; i < n; i++) {
    const int power = n - 1 - i;
    powers.push_back(power == 0 ? "1" : power == 1 ? "x" : "x^" + std::to_string(power));
  }
  TracedArray coefficients = t.array("coefficients", values);
  TracedGrid division = t.table("division", {"carried × " + std::to_string(c), "running value"}, powers);
  t.set("x", c);
  const int result = horner(coefficients, c, division, t);
  for (int i = 0; i < n - 1; i++) {
    division.mark(1, i, "path");
  }
  division.mark(1, n - 1, "target");
  if (result == 0) {
    t.note("p(" + std::to_string(c) + ") = 0, so " + divisor(c) +
           " divides p exactly: the other running values are the quotient's coefficients");
  } else {
    t.note("p(" + std::to_string(c) + ") = " + std::to_string(result) + ". It is also the remainder when p is divided by " +
           divisor(c) + "; the other running values are the quotient");
  }
}

ALGOVIZ_TOPIC("mathematics/horners-method", run)

}  // namespace
