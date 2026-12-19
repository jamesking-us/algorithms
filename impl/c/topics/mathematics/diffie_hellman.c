// Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.
#include <stdint.h>

#include "algoviz/topic.h"

enum { P = 0, G = 1, A = 2, B = 3 };  // the columns of the public table: what an eavesdropper sees
enum { SECRET = 0, SENDS = 1, RECEIVES = 2, SHARED = 3 };  // the columns of the parties table
enum { ALICE = 0, BOB = 1 };  // its rows

// The bits of n as they are written in binary: the most significant first.
static AvInts binary_digits(int n) {
  AvInts digits = {0};
  av_push(&digits, n % 2);
  n /= 2;
  while (n > 0) {
    av_push(&digits, n % 2);
    n /= 2;
  }
  for (int i = 0, j = digits.len - 1; i < j; i++, j--) {
    const int swap = digits.items[i];
    digits.items[i] = digits.items[j];
    digits.items[j] = swap;
  }
  return digits;
}

// A table of the bits of an exponent, the most significant on the left.
static AvGrid *bits_of(int exponent, const char *name, AvTracer *t) {
  const AvInts digits = binary_digits(exponent);
  AvStrs places = {0};  // the bit under k is worth 2^k
  for (int k = digits.len - 1; k >= 0; k--) {
    av_push(&places, av_format("%d", k));
  }
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  av_json_push(values, av_int_list(digits.items, digits.len));
  av_json_put(spec, "row_labels", av_str_list(&name, 1));
  av_json_put(spec, "col_labels", av_str_list(places.items, places.len));
  return av_grid(t, av_format("bits of %s", name), spec);
}

// Return base to the power whose bits are in the table, modulo modulus, squaring once for each bit.
// The modulus must be below 2^31, so that every product is below 2^62.
static int power_mod(int base, AvGrid *bits, int modulus, AvTracer *t) {
  const int count = av_grid_cols(bits);
  for (int i = 0; i < count; i++) {
    if (av_grid_value(bits, 0, i) == 1) {
      av_grid_mark(bits, 0, i, "idle");  // clear the marks left by an earlier use of the same exponent
    }
  }
  int64_t result = 1 % modulus;
  int64_t square = base % modulus;  // the base to the power 1, then 2, 4, 8, ...
  av_set(t, "result", av_int(result));
  av_set(t, "square", av_int(square));
  for (int i = count - 1; i >= 0; i--) {  // from the least significant bit
    if (av_grid_get(bits, 0, i) == 1) {
      result = result * square % modulus;  // this power of two is part of the exponent
      av_grid_mark(bits, 0, i, "path");
      av_set(t, "result", av_int(result));
    }
    if (i > 0) {  // after the last bit, another square would never be used
      square = square * square % modulus;
      av_set(t, "square", av_int(square));
    }
  }
  av_set(t, "square", av_null());
  av_set(t, "result", av_null());
  return (int)result;
}

// The table of what was sent in the open, and the shared secret.
typedef struct {
  AvGrid *public_table;
  int secret;
} Exchange;

// Run the exchange. p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents,
// from 1 to p - 2.
static Exchange exchange(int p, int g, int a, int b, AvTracer *t) {
  AvGrid *public_table = av_table(t, "public", ((const char *[]){"sent"}), 1, ((const char *[]){"p", "g", "A", "B"}), 4);
  av_grid_set(public_table, 0, P, p);
  av_grid_set(public_table, 0, G, g);
  AvGrid *parties = av_table(t, "parties", ((const char *[]){"Alice", "Bob"}), 2,
                             ((const char *[]){"secret", "sends", "receives", "shared"}), 4);
  av_grid_set(parties, ALICE, SECRET, a);
  av_grid_set(parties, BOB, SECRET, b);
  AvGrid *bits_a = bits_of(a, "a", t);
  AvGrid *bits_b = bits_of(b, "b", t);

  av_note(t, "Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem");
  const int a_public = power_mod(g, bits_a, p, t);
  av_grid_set(parties, ALICE, SENDS, a_public);
  av_grid_set(public_table, 0, A, a_public);
  av_note(t, "Bob sends B = g^b mod p");
  const int b_public = power_mod(g, bits_b, p, t);
  av_grid_set(parties, BOB, SENDS, b_public);
  av_grid_set(public_table, 0, B, b_public);

  av_grid_set(parties, ALICE, RECEIVES, b_public);
  av_grid_set(parties, BOB, RECEIVES, a_public);
  av_note(t, "Alice raises B to her secret a: (g^b)^a = g^(a·b)");
  const int alice_secret = power_mod(b_public, bits_a, p, t);
  av_grid_set(parties, ALICE, SHARED, alice_secret);
  av_note(t, "Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number");
  const int bob_secret = power_mod(a_public, bits_b, p, t);
  av_grid_set(parties, BOB, SHARED, bob_secret);
  av_grid_mark(parties, ALICE, SHARED, "path");
  av_grid_mark(parties, BOB, SHARED, "path");
  return (Exchange){public_table, alice_secret};
}

// Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p.
static int eavesdrop(AvGrid *public_table, AvTracer *t) {
  const int p = av_grid_get(public_table, 0, P);
  const int g = av_grid_get(public_table, 0, G);
  const int a_public = av_grid_get(public_table, 0, A);
  av_notef(t, "An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = %d", a_public);
  AvStrs exponents = {0};
  for (int x = 1; x < p; x++) {
    av_push(&exponents, av_format("%d", x));
  }
  AvGrid *tries = av_table(t, "g^x", ((const char *[]){"g^x"}), 1, exponents.items, exponents.len);
  int64_t value = 1;
  int x = 0;
  while (1) {  // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
    x++;
    value = value * g % p;
    av_grid_set(tries, 0, x - 1, (int)value);
    if (value == a_public) {
      break;
    }
  }
  av_grid_mark(tries, 0, x - 1, "target");
  av_notef(t, "g^%d = A, so %d does the work of Alice's secret: raise B to it", x, x);
  const int b_public = av_grid_get(public_table, 0, B);
  AvGrid *bits_x = bits_of(x, "x", t);
  const int secret = power_mod(b_public, bits_x, p, t);
  av_set(t, "overheard secret", av_int(secret));
  return secret;
}

static void run(const AvJson *input, AvTracer *t) {
  Exchange done = exchange((int)av_get_int(input, "p"), (int)av_get_int(input, "g"), (int)av_get_int(input, "a"),
                           (int)av_get_int(input, "b"), t);
  if (av_has(input, "eavesdrop") && av_get_bool(input, "eavesdrop")) {
    eavesdrop(done.public_table, t);
  }
}

ALGOVIZ_TOPIC("mathematics/diffie-hellman", run);
