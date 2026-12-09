// Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
// prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int PRIME = 0, POWER = 1, PHI = 2;  // the columns of the factor table
const int WIDTH = 10;  // numbers per row of the sieve table, so that k sits in row k / 10, column k % 10

// How many different primes divide n, so that the factor table has a row for each.
int count_prime_factors(int n) {
  int count = 0;
  for (std::int64_t p = 2; p * p <= n; p++) {
    if (n % p == 0) {
      count++;
      while (n % p == 0) {
        n /= static_cast<int>(p);
      }
    }
  }
  return count + (n > 1 ? 1 : 0);
}

// Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.
// n must be from 1 to 2^31 - 1.
int totient(int n, Tracer& t) {
  const int rows = count_prime_factors(n);
  std::vector<std::string> row_labels{"start"};
  for (int i = 0; i < rows; i++) {
    row_labels.push_back(std::to_string(i + 1));
  }
  TracedGrid table = t.table("factors of " + std::to_string(n), row_labels, {"p", "power", "φ"});
  int phi = n;  // start from all n numbers, then strike out the multiples of each prime factor in turn
  table.set(0, PHI, phi);
  int row = 0;
  int rest = n;  // what is left of n once the primes found so far are divided out
  // p * p is computed in 64 bits: for a prime rest near 2^31, p passes 46340 and p * p passes 2^31.
  for (std::int64_t p = 2; p * p <= rest; p++) {  // a composite rest has a prime factor no larger than its square root
    const int prime = static_cast<int>(p);
    if (rest % prime == 0) {
      int power = 0;
      while (rest % prime == 0) {
        rest /= prime;
        power++;
      }
      phi = phi / prime * (prime - 1);  // one number in every p is a multiple of p: keep the other p - 1
      row++;
      table.set(row, PRIME, prime);
      table.set(row, POWER, power);
      table.set(row, PHI, phi);
    }
  }
  if (rest > 1) {  // what is left has no factor up to its square root: it is a prime
    phi = phi / rest * (rest - 1);
    row++;
    table.set(row, PRIME, rest);
    table.set(row, POWER, 1);
    table.set(row, PHI, phi);
  }
  table.mark(row, PHI, "path");
  t.note("φ(" + std::to_string(n) + ") = " + std::to_string(phi) + ": that many numbers from 1 to " + std::to_string(n) +
         " share no factor with it");
  return phi;
}

// The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank.
Json sieve_table(int n) {
  std::vector<Json> numbers;
  for (int k = 0; k <= n; k++) {
    numbers.push_back(k >= 1 ? Json(k) : Json());
  }
  while (numbers.size() % WIDTH != 0) {
    numbers.push_back(Json());
  }
  Json::Array rows, row_labels, col_labels;
  for (std::size_t k = 0; k < numbers.size(); k += WIDTH) {
    rows.push_back(Json(Json::Array(numbers.begin() + static_cast<std::ptrdiff_t>(k),
                                    numbers.begin() + static_cast<std::ptrdiff_t>(k) + WIDTH)));
    row_labels.push_back(Json(std::to_string(k)));
  }
  for (int c = 0; c < WIDTH; c++) {
    col_labels.push_back(Json("+" + std::to_string(c)));
  }
  return Json(Json::Object{{"values", Json(std::move(rows))},
                           {"row_labels", Json(std::move(row_labels))},
                           {"col_labels", Json(std::move(col_labels))}});
}

// Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p).
void totient_sieve(TracedGrid& phi, int n, Tracer& t) {
  for (int p = 2; p <= n; p++) {
    if (phi.get(phi.row(p), phi.col(p)) != p) {
      continue;  // a smaller prime has already changed it, so p is not prime
    }
    t.set("p", p);
    phi.mark_cell(p, "done");  // untouched by every smaller prime: p is prime
    for (int multiple = p; multiple <= n; multiple += p) {
      const int value = phi.get(phi.row(multiple), phi.col(multiple));
      phi.set_cell(multiple, value / p * (p - 1));  // exact: only smaller primes have divided it, so p still does
    }
  }
  t.set("p", Json());
}

void run(const Json& input, Tracer& t) {
  const int number = static_cast<int>(input["number"].as_int());
  totient(number, t);
  const int n = static_cast<int>(input["n"].as_int());
  TracedGrid phi = t.grid("phi", sieve_table(n));
  t.note("Now every number up to " + std::to_string(n) +
         " at once: phi[k] starts at k, found at row label + column label");
  totient_sieve(phi, n, t);
  if (number <= n) {
    phi.mark_cell(number, "target");
    const int value = phi.get(phi.row(number), phi.col(number));
    t.note("The sieve agrees: phi[" + std::to_string(number) + "] = " + std::to_string(value));
  }
}

ALGOVIZ_TOPIC("mathematics/euler-totient", run)

}  // namespace
