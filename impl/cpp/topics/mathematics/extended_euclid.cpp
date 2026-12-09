// Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int Q = 0, R = 1, X = 2, Y = 3;  // the columns of the table

// The greatest common divisor g of a and b, with coefficients that make it: a·x + b·y = g.
struct Bezout {
  int g, x, y;
};

// How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.
int count_divisions(int a, int b) {
  int count = 0;
  while (b != 0) {
    a = std::exchange(b, a % b);
    count++;
  }
  return count;
}

// Return g, x and y where g is the greatest common divisor of a and b, and a·x + b·y = g.
// Neither number may be negative, and both must be below 2^30.
Bezout extended_gcd(int a, int b, Tracer& t) {
  const int rows = count_divisions(a, b) + 2;
  std::vector<std::string> row_labels;
  for (int i = 0; i < rows; i++) {
    row_labels.push_back(std::to_string(i));
  }
  TracedGrid table = t.table("table", row_labels, {"q", "r", "x", "y"});
  // Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
  int old_r = a, old_x = 1, old_y = 0;
  table.set(0, R, old_r);
  table.set(0, X, old_x);
  table.set(0, Y, old_y);
  int r = b, x = 0, y = 1;
  table.set(1, R, r);
  table.set(1, X, x);
  table.set(1, Y, y);

  int i = 1;  // the row that holds r, x and y
  while (r != 0) {
    const int q = old_r / r;
    // The next row is the row before, minus q times this row. The equation stays true.
    old_r = std::exchange(r, old_r - q * r);
    old_x = std::exchange(x, old_x - q * x);
    old_y = std::exchange(y, old_y - q * y);
    i++;
    table.set(i, Q, q);
    table.set(i, R, r);
    table.set(i, X, x);
    table.set(i, Y, y);
  }

  // The last row whose remainder is not zero holds the answer.
  table.mark(i - 1, R, "path");
  table.mark(i - 1, X, "path");
  table.mark(i - 1, Y, "path");
  t.note(std::to_string(a) + " × " + std::to_string(old_x) + " + " + std::to_string(b) + " × " +
         std::to_string(old_y) + " = " + std::to_string(old_r));
  return {old_r, old_x, old_y};
}

// Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or nothing if there is none.
std::optional<int> modular_inverse(int a, int modulus, Tracer& t) {
  const Bezout found = extended_gcd(modulus, a, t);
  if (found.g != 1) {
    t.note(std::to_string(a) + " and " + std::to_string(modulus) + " share the factor " + std::to_string(found.g) +
           ", so " + std::to_string(a) + " has no inverse modulo " + std::to_string(modulus));
    return std::nullopt;
  }
  // modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
  const int inverse = (found.y % modulus + modulus) % modulus;  // y may be negative: bring it into 0 to modulus - 1
  t.set("inverse", inverse);
  t.note(std::to_string(a) + " × " + std::to_string(inverse) + " leaves 1 when divided by " + std::to_string(modulus) +
         ": " + std::to_string(inverse) + " is the inverse of " + std::to_string(a) + " modulo " +
         std::to_string(modulus));
  return inverse;
}

void run(const Json& input, Tracer& t) {
  const int a = static_cast<int>(input["a"].as_int());
  if (input.contains("modulus")) {
    modular_inverse(a, static_cast<int>(input["modulus"].as_int()), t);
  } else {
    extended_gcd(a, static_cast<int>(input["b"].as_int()), t);
  }
}

ALGOVIZ_TOPIC("mathematics/extended-euclid", run)

}  // namespace
