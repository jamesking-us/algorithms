// Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time.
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

// Return base to the power exponent, modulo modulus. The modulus must be below 2^31.
int power_mod(int base, int exponent, int modulus, Tracer& t) {
  TracedArray bits = t.array("bits", binary_digits(exponent));
  // Two numbers below 2^31 have a product below 2^62, which 64 bits hold.
  std::int64_t result = 1 % modulus;
  std::int64_t square = base % modulus;  // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
  int multiplications = 0;
  t.set("result", result);
  t.set("square", square);
  for (int i = bits.size() - 1; i >= 0; i--) {  // from the least significant bit
    bits.range("bits left", 0, i);
    if (bits.get(i) == 1) {
      result = result * square % modulus;  // this power of two is part of the exponent
      multiplications++;
      bits.mark(i, "path");
      t.set("result", result);
    }
    if (i > 0) {  // after the last bit, another square would never be used
      square = square * square % modulus;
      multiplications++;
      t.set("square", square);
    }
  }
  bits.range("bits left", 0, -1);
  t.set("multiplications", multiplications);
  t.note("Multiplying by the base one step at a time would take " + std::to_string(std::max(exponent - 1, 0)) +
         " multiplications");
  return static_cast<int>(result);
}

void run(const Json& input, Tracer& t) {
  power_mod(static_cast<int>(input["base"].as_int()), static_cast<int>(input["exponent"].as_int()),
            static_cast<int>(input["modulus"].as_int()), t);
}

ALGOVIZ_TOPIC("mathematics/fast-exponentiation", run)

}  // namespace
