// Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int P = 0, G = 1, A = 2, B = 3;  // the columns of the public table: what an eavesdropper sees
const int SECRET = 0, SENDS = 1, RECEIVES = 2, SHARED = 3;  // the columns of the parties table
const int ALICE = 0, BOB = 1;  // its rows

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

// A table of the bits of an exponent, the most significant on the left.
TracedGrid bits_of(int exponent, const std::string& name, Tracer& t) {
  const std::vector<int> digits = binary_digits(exponent);
  std::vector<std::string> places;  // the bit under k is worth 2^k
  for (int k = static_cast<int>(digits.size()) - 1; k >= 0; k--) {
    places.push_back(std::to_string(k));
  }
  return t.grid("bits of " + name, Json(Json::Object{{"values", Json(Json::Array{Json(digits)})},
                                                     {"row_labels", Json(Json::Array{Json(name)})},
                                                     {"col_labels", Json(places)}}));
}

// Return base to the power whose bits are in the table, modulo modulus, squaring once for each bit.
// The modulus must be below 2^31, so that every product is below 2^62.
int power_mod(int base, TracedGrid& bits, int modulus, Tracer& t) {
  const int count = bits.cols();
  for (int i = 0; i < count; i++) {
    if (bits.value(0, i) == 1) {
      bits.mark(0, i, "idle");  // clear the marks left by an earlier use of the same exponent
    }
  }
  std::int64_t result = 1 % modulus;
  std::int64_t square = base % modulus;  // the base to the power 1, then 2, 4, 8, ...
  t.set("result", result);
  t.set("square", square);
  for (int i = count - 1; i >= 0; i--) {  // from the least significant bit
    if (bits.get(0, i) == 1) {
      result = result * square % modulus;  // this power of two is part of the exponent
      bits.mark(0, i, "path");
      t.set("result", result);
    }
    if (i > 0) {  // after the last bit, another square would never be used
      square = square * square % modulus;
      t.set("square", square);
    }
  }
  t.set("square", Json());
  t.set("result", Json());
  return static_cast<int>(result);
}

// The table of what was sent in the open, and the shared secret.
struct Exchange {
  TracedGrid public_table;
  int secret;
};

// Run the exchange. p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents,
// from 1 to p - 2.
Exchange exchange(int p, int g, int a, int b, Tracer& t) {
  TracedGrid public_table = t.table("public", {"sent"}, {"p", "g", "A", "B"});
  public_table.set(0, P, p);
  public_table.set(0, G, g);
  TracedGrid parties = t.table("parties", {"Alice", "Bob"}, {"secret", "sends", "receives", "shared"});
  parties.set(ALICE, SECRET, a);
  parties.set(BOB, SECRET, b);
  TracedGrid bits_a = bits_of(a, "a", t);
  TracedGrid bits_b = bits_of(b, "b", t);

  t.note("Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem");
  const int a_public = power_mod(g, bits_a, p, t);
  parties.set(ALICE, SENDS, a_public);
  public_table.set(0, A, a_public);
  t.note("Bob sends B = g^b mod p");
  const int b_public = power_mod(g, bits_b, p, t);
  parties.set(BOB, SENDS, b_public);
  public_table.set(0, B, b_public);

  parties.set(ALICE, RECEIVES, b_public);
  parties.set(BOB, RECEIVES, a_public);
  t.note("Alice raises B to her secret a: (g^b)^a = g^(a·b)");
  const int alice_secret = power_mod(b_public, bits_a, p, t);
  parties.set(ALICE, SHARED, alice_secret);
  t.note("Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number");
  const int bob_secret = power_mod(a_public, bits_b, p, t);
  parties.set(BOB, SHARED, bob_secret);
  parties.mark(ALICE, SHARED, "path");
  parties.mark(BOB, SHARED, "path");
  return {public_table, alice_secret};
}

// Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p.
int eavesdrop(TracedGrid& public_table, Tracer& t) {
  const int p = public_table.get(0, P);
  const int g = public_table.get(0, G);
  const int a_public = public_table.get(0, A);
  t.note("An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = " +
         std::to_string(a_public));
  std::vector<std::string> exponents;
  for (int x = 1; x < p; x++) {
    exponents.push_back(std::to_string(x));
  }
  TracedGrid tries = t.table("g^x", {"g^x"}, exponents);
  std::int64_t value = 1;
  int x = 0;
  while (true) {  // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
    x++;
    value = value * g % p;
    tries.set(0, x - 1, static_cast<int>(value));
    if (value == a_public) {
      break;
    }
  }
  tries.mark(0, x - 1, "target");
  t.note("g^" + std::to_string(x) + " = A, so " + std::to_string(x) + " does the work of Alice's secret: raise B to it");
  const int b_public = public_table.get(0, B);
  TracedGrid bits_x = bits_of(x, "x", t);
  const int secret = power_mod(b_public, bits_x, p, t);
  t.set("overheard secret", secret);
  return secret;
}

void run(const Json& input, Tracer& t) {
  Exchange done = exchange(static_cast<int>(input["p"].as_int()), static_cast<int>(input["g"].as_int()),
                           static_cast<int>(input["a"].as_int()), static_cast<int>(input["b"].as_int()), t);
  if (input.contains("eavesdrop") && input["eavesdrop"].as_bool()) {
    eavesdrop(done.public_table, t);
  }
}

ALGOVIZ_TOPIC("mathematics/diffie-hellman", run)

}  // namespace
