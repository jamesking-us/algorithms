// Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The bits of n as they are written in binary: the most significant first.
std::vector<int> binary_digits(int n) {
  std::vector<int> digits{n % 2};
  n /= 2;
  while (n > 0) {
    digits.push_back(n % 2);
    n /= 2;
  }
  std::reverse(digits.begin(), digits.end());
  return digits;
}

// Write a × b into product, which may be a or b itself: every entry is worked out before any is written.
// With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
void multiply(TracedGrid& a, TracedGrid& b, TracedGrid& product, std::int64_t modulus) {
  std::int64_t entries[2][2] = {{0, 0}, {0, 0}};
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      std::int64_t total = 0;
      for (int k = 0; k < 2; k++) {  // row i of a times column j of b
        const std::int64_t left = a.get(i, k);
        const std::int64_t right = b.get(k, j);
        total += left * right;
      }
      entries[i][j] = modulus > 0 ? total % modulus : total;
    }
  }
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      product.set(i, j, static_cast<int>(entries[i][j]));
    }
  }
}

// Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.
// [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
// moves the pair (F(k + 1), F(k)) one step along.
int fibonacci(int n, int modulus, Tracer& t) {
  const std::vector<std::string> labels{"0", "1"};
  TracedGrid result = t.table("result", labels, labels);
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      result.set(i, j, i == j ? 1 : 0);  // the identity: the matrix to the power 0
    }
  }
  TracedGrid power = t.table("power", labels, labels);
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      power.set(i, j, i == 1 && j == 1 ? 0 : 1);  // the matrix to the power 1, then 2, 4, 8, ...
    }
  }
  const std::vector<int> digits = binary_digits(n);
  const int count = static_cast<int>(digits.size());
  std::vector<std::string> places;  // the bit under k is worth 2^k
  for (int k = count - 1; k >= 0; k--) {
    places.push_back(std::to_string(k));
  }
  TracedGrid bits = t.grid("bits of n", Json(Json::Object{{"values", Json(Json::Array{Json(digits)})},
                                                          {"row_labels", Json(Json::Array{Json("n")})},
                                                          {"col_labels", Json(places)}}));
  for (int i = count - 1; i >= 0; i--) {  // from the least significant bit
    if (bits.get(0, i) == 1) {
      multiply(result, power, result, modulus);  // this power of two is part of n
      bits.mark(0, i, "path");
    }
    if (i > 0) {  // after the last bit, another square would never be used
      multiply(power, power, power, modulus);
      t.set("power of the matrix", std::int64_t{1} << (count - i));
    }
  }
  const int answer = result.get(0, 1);
  result.mark(0, 1, "path");
  t.set("F(n)", answer);
  if (modulus > 0) {
    t.note("F(" + std::to_string(n) + ") leaves " + std::to_string(answer) + " when divided by " +
           std::to_string(modulus));
  } else {
    t.note("F(" + std::to_string(n) + ") = " + std::to_string(answer));
  }
  return answer;
}

void run(const Json& input, Tracer& t) {
  const int modulus = input.contains("modulus") ? static_cast<int>(input["modulus"].as_int()) : 0;
  fibonacci(static_cast<int>(input["n"].as_int()), modulus, t);
}

ALGOVIZ_TOPIC("mathematics/matrix-exponentiation", run)

}  // namespace
