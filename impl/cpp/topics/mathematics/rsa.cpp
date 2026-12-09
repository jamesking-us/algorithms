// RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int P = 0, Q = 1, N = 2, PHI = 3, E = 4, D = 5;  // the columns of the key
const int QUOTIENT = 0, REMAINDER = 1, MULTIPLE = 2;  // the columns of the Euclid table

int gcd(int a, int b) {
  while (b != 0) {
    const int r = a % b;
    a = b;
    b = r;
  }
  return a;
}

// How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.
int count_divisions(int a, int b) {
  int count = 0;
  while (b != 0) {
    const int r = a % b;
    a = b;
    b = r;
    count++;
  }
  return count;
}

// Return the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean algorithm.
// e and phi must share no factor. Only the multiple of e is kept: every row has r ≡ e·y, modulo phi.
int inverse(int e, int phi, Tracer& t) {
  const int rows = count_divisions(phi, e) + 2;
  std::vector<std::string> row_labels;
  for (int i = 0; i < rows; i++) {
    row_labels.push_back(std::to_string(i));
  }
  TracedGrid table = t.table("euclid", row_labels, {"q", "r", "y"});
  int old_r = phi, old_y = 0;  // phi ≡ e·0
  table.set(0, REMAINDER, old_r);
  table.set(0, MULTIPLE, old_y);
  int r = e, y = 1;  // e ≡ e·1
  table.set(1, REMAINDER, r);
  table.set(1, MULTIPLE, y);
  int i = 1;  // the row that holds r and y
  while (r != 0) {
    const int q = old_r / r;
    // The row before, minus q times this row: the congruence stays true.
    const int next_r = old_r - q * r;
    old_r = r;
    r = next_r;
    const int next_y = old_y - q * y;
    old_y = y;
    y = next_y;
    i++;
    table.set(i, QUOTIENT, q);
    table.set(i, REMAINDER, r);
    table.set(i, MULTIPLE, y);
  }
  // The last remainder before 0 is the common divisor, 1, so 1 ≡ e·old_y.
  table.mark(i - 1, REMAINDER, "path");
  table.mark(i - 1, MULTIPLE, "path");
  int d = old_y;
  if (d < 0) {
    d += phi;  // the same number modulo phi, brought into the range 0 to phi - 1
  }
  t.note(std::to_string(e) + " × " + std::to_string(d) + " leaves 1 when divided by " + std::to_string(phi) +
         ": d = " + std::to_string(d));
  return d;
}

// A key: the public key is n and e; the private key is n and d.
struct Key {
  TracedGrid table;
  int n, e, d;
};

// Make a key. p and q must be different odd primes with a product below 2^31. If e shares a
// factor with (p - 1)(q - 1), the next odd numbers are tried.
Key make_key(int p, int q, int e, Tracer& t) {
  TracedGrid key = t.table("key", {"key"}, {"p", "q", "n", "φ", "e", "d"});
  key.set(0, P, p);
  key.set(0, Q, q);
  const int n = p * q;
  key.set(0, N, n);
  const int phi = (p - 1) * (q - 1);  // how many numbers below n share no factor with n
  key.set(0, PHI, phi);
  t.note("For every m below n and every k, m to the power k·" + std::to_string(phi) +
         " + 1 leaves m when divided by n");
  int common = gcd(e, phi);
  while (common != 1) {
    t.note(std::to_string(e) + " and " + std::to_string(phi) + " share the factor " + std::to_string(common) +
           ", so " + std::to_string(e) + " has no inverse modulo " + std::to_string(phi) + ": try " +
           std::to_string(e + 2));
    e += 2;
    common = gcd(e, phi);
  }
  key.set(0, E, e);
  const int d = inverse(e, phi, t);
  key.set(0, D, d);
  // e·d = k·phi + 1, so raising to e and then to d gives back what was there.
  for (int column : {N, E}) {
    key.mark(0, column, "done");
  }
  key.mark(0, D, "path");
  t.note("Publish n = " + std::to_string(n) + " and e = " + std::to_string(e) +
         "; keep d secret. Without p and q, finding d means factoring n");
  return {key, n, e, d};
}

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

// Return base to the power exponent, modulo modulus, squaring once for each bit of the exponent.
// The modulus must be below 2^31, so that every product is below 2^62.
int power_mod(int base, int exponent, int modulus, const std::string& name, Tracer& t) {
  const std::vector<int> digits = binary_digits(exponent);
  std::vector<std::string> places;  // the bit under k is worth 2^k
  for (int k = static_cast<int>(digits.size()) - 1; k >= 0; k--) {
    places.push_back(std::to_string(k));
  }
  TracedGrid bits = t.grid("bits of " + name, Json(Json::Object{{"values", Json(Json::Array{Json(digits)})},
                                                                {"row_labels", Json(Json::Array{Json(name)})},
                                                                {"col_labels", Json(places)}}));
  std::int64_t result = 1 % modulus;
  std::int64_t square = base % modulus;  // the base to the power 1, then 2, 4, 8, ...
  t.set("result", result);
  t.set("square", square);
  for (int i = static_cast<int>(digits.size()) - 1; i >= 0; i--) {  // from the least significant bit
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

void run(const Json& input, Tracer& t) {
  const int p = static_cast<int>(input["p"].as_int());
  const int q = static_cast<int>(input["q"].as_int());
  Key key = make_key(p, q, static_cast<int>(input["e"].as_int()), t);
  const std::string e = std::to_string(key.e);
  const std::string d = std::to_string(key.d);
  if (input.contains("message")) {
    const int message = static_cast<int>(input["message"].as_int());
    t.set("message", message);
    t.note("Encrypt " + std::to_string(message) + ": raise it to the power e = " + e +
           ", modulo n. Anyone with the public key can");
    key.table.get(0, E);
    const int cipher = power_mod(message, key.e, key.n, "e", t);
    t.set("ciphertext", cipher);
    t.note("Decrypt " + std::to_string(cipher) + ": raise it to the power d = " + d +
           ", modulo n. Only the holder of d can");
    key.table.get(0, D);
    const int plain = power_mod(cipher, key.d, key.n, "d", t);
    t.set("decrypted", plain);
    t.note(std::to_string(message) + " to the power e·d is " + std::to_string(plain) +
           " again, modulo n: the message is back");
  } else {
    const int digest = static_cast<int>(input["digest"].as_int());
    t.set("digest", digest);
    t.note("Sign " + std::to_string(digest) + ": raise it to the power d = " + d +
           ", modulo n. Only the holder of d can");
    key.table.get(0, D);
    const int signature = power_mod(digest, key.d, key.n, "d", t);
    t.set("signature", signature);
    t.note("Check " + std::to_string(signature) + ": raise it to the power e = " + e +
           ", modulo n. Anyone with the public key can");
    key.table.get(0, E);
    const int check = power_mod(signature, key.e, key.n, "e", t);
    t.set("checked", check);
    if (check == digest) {
      t.note("The check gives " + std::to_string(digest) + " back: the signature was made with d");
    } else {
      t.note("The check gives " + std::to_string(check) + ", not " + std::to_string(digest) +
             ": the signature is not valid");
    }
  }
}

ALGOVIZ_TOPIC("mathematics/rsa", run)

}  // namespace
