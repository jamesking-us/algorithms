// Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//
// Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
// a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
// steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BABY = 0;  // the rows of the steps table
const int GIANT = 1;

// base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31.
long long power_mod(long long base, long long exponent, long long modulus) {
  long long result = 1 % modulus;
  base %= modulus;
  while (exponent > 0) {
    if (exponent % 2 == 1) {
      result = result * base % modulus;
    }
    base = base * base % modulus;
    exponent /= 2;
  }
  return result;
}

// The exponent stored with key in the table, or −1 if key is not there.
int find(TracedBuckets& table, int key) {
  const int bucket = key % table.count();
  table.probe(bucket);
  for (int i = 0; i < table.size(bucket); i++) {
    if (table.key(bucket, i) == key) {
      return table.value(bucket, i);
    }
  }
  return -1;
}

// Return the smallest x ≥ 0 with a^x ≡ b (mod p), or nothing if there is none.
//
// p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
// the m = ⌈√p⌉ steps.
std::optional<int> discrete_log(int a, int b, int p, TracedBuckets& table, TracedGrid& steps, Tracer& t) {
  const int m = steps.cols();
  t.set("m", m);
  // Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
  int value = 1;
  for (int j = 0; j < m; j++) {
    steps.set(BABY, j, value);
    if (find(table, value) >= 0) {
      steps.mark(BABY, j, "rejected");  // a repeat: the smaller exponent is already stored
    } else {
      table.put(value % table.count(), value, j);
    }
    value = static_cast<int>(1LL * value * a % p);
  }
  // Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
  const int factor = static_cast<int>(power_mod(power_mod(a, p - 2, p), m, p));  // a^(−m): by Fermat, a^(p−2) is the inverse of a
  t.set("a^(-m)", factor);
  int gamma = b % p;
  for (int i = 0; i < m; i++) {
    steps.set(GIANT, i, gamma);
    const int j = find(table, gamma);
    if (j >= 0) {
      steps.mark(BABY, j, "path");
      steps.mark(GIANT, i, "path");
      const int x = i * m + j;
      t.set("x", x);
      t.note(std::to_string(a) + "^" + std::to_string(j) + " ≡ " + std::to_string(b) + " · " + std::to_string(a) +
             "^(-" + std::to_string(m) + "·" + std::to_string(i) + ") (mod " + std::to_string(p) + "), so " +
             std::to_string(a) + "^(" + std::to_string(i) + "·" + std::to_string(m) + " + " + std::to_string(j) +
             ") ≡ " + std::to_string(b) + ": x = " + std::to_string(x));
      return x;
    }
    steps.mark(GIANT, i, "visited");
    gamma = static_cast<int>(1LL * gamma * factor % p);
  }
  t.note("No giant step meets a baby step: no power of " + std::to_string(a) + " is " + std::to_string(b) +
         " modulo " + std::to_string(p));
  return std::nullopt;
}

// m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p.
int steps_for(int p) {
  int m = 1;
  while (1LL * m * m < p) {
    m++;
  }
  return m;
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Repeat");
  const int a = static_cast<int>(input["a"].as_int());
  const int b = static_cast<int>(input["b"].as_int());
  const int p = static_cast<int>(input["p"].as_int());
  t.set("a", a);
  t.set("b", b);
  t.set("p", p);
  const int m = steps_for(p);
  TracedBuckets table = t.buckets("baby steps", static_cast<int>(input["buckets"].as_int()));
  std::vector<std::string> columns;
  for (int k = 0; k < m; k++) {
    columns.push_back(std::to_string(k));
  }
  TracedGrid steps = t.table("steps", {"a^j", "b·a^(-m·i)"}, columns);
  discrete_log(a, b, p, table, steps, t);
}

ALGOVIZ_TOPIC("mathematics/baby-step-giant-step", run)

}  // namespace
