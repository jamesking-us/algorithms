// The Miller-Rabin primality test: look for a base whose powers prove that n is composite.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<int> kBases = {2, 3, 5, 7};  // no composite below 3,215,031,751 fools all four

// base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1.
std::int64_t power_mod(std::int64_t base, std::int64_t exponent, std::int64_t modulus) {
  std::int64_t result = 1;
  std::int64_t square = base % modulus;
  while (exponent > 0) {
    if (exponent % 2 == 1) {
      result = result * square % modulus;
    }
    square = square * square % modulus;
    exponent /= 2;
  }
  return result;
}

// Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits.
bool is_prime(std::int64_t n, Tracer& t) {
  const std::string number = std::to_string(n);
  if (n < 2) {
    t.note(number + " is below 2, and the primes start at 2");
    return false;
  }
  if (n % 2 == 0) {
    t.note(n == 2 ? "2 is the only even prime" : number + " is even: 2 divides it");
    return n == 2;
  }

  // Write n - 1 as d times a power of two, with d odd.
  std::int64_t d = n - 1;
  int s = 0;
  t.set("d", d);
  t.set("s", s);
  while (d % 2 == 0) {
    d /= 2;
    s++;
    t.set("d", d);
    t.set("s", s);
  }
  const std::string odd = std::to_string(d);
  t.note(number + " − 1 = " + odd + " × " + std::to_string(std::int64_t{1} << s) + ", and " + odd + " is odd");

  std::vector<int> bases;
  std::vector<std::string> base_labels, exponents;
  for (int a : kBases) {
    if (a < n) {
      bases.push_back(a);
      base_labels.push_back(std::to_string(a));
    }
  }
  for (int r = 0; r < s; r++) {
    exponents.push_back(std::to_string(d << r));  // d, 2d, 4d, ... up to (n - 1) / 2
  }
  TracedGrid powers = t.table("powers", base_labels, exponents);  // powers[a][e] = a^e mod n
  TracedList witnesses = t.list("witnesses");
  for (int row = 0; row < static_cast<int>(bases.size()); row++) {
    std::int64_t x = power_mod(bases[row], d, n);
    powers.set(row, 0, static_cast<int>(x));
    int column = 0;
    bool passed = x == 1 || x == n - 1;
    while (!passed && column < s - 1) {
      x = x * x % n;  // the next power in the row is the square of this one
      column++;
      powers.set(row, column, static_cast<int>(x));
      passed = x == n - 1;
    }
    if (passed) {
      powers.mark(row, column, "done");  // a prime would do this too: the base says nothing against n
    } else {
      powers.mark(row, column, "rejected");  // no prime leaves such a row: n is composite
      witnesses.append(bases[row]);
    }
  }

  const bool prime = witnesses.size() == 0;
  t.set("prime", std::string(prime ? "yes" : "no"));
  if (prime) {
    t.note("No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: " + number +
           " is prime");
  } else {
    t.note("One witness is proof enough: " + number + " is composite");
  }
  return prime;
}

void run(const Json& input, Tracer& t) { is_prime(input["n"].as_int(), t); }

ALGOVIZ_TOPIC("mathematics/miller-rabin", run)

}  // namespace
