// RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n.
#include "algoviz/topic.h"

enum { P = 0, Q = 1, N = 2, PHI = 3, E = 4, D = 5 };  // the columns of the key
enum { QUOTIENT = 0, REMAINDER = 1, MULTIPLE = 2 };   // the columns of the Euclid table

static int gcd(int a, int b) {
  while (b != 0) {
    const int r = a % b;
    a = b;
    b = r;
  }
  return a;
}

// How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.
static int count_divisions(int a, int b) {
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
static int inverse(int e, int phi, AvTracer *t) {
  const int rows = count_divisions(phi, e) + 2;
  const char **row_labels = AV_NEW(const char *, rows);
  for (int i = 0; i < rows; i++) {
    row_labels[i] = av_format("%d", i);
  }
  AvGrid *table = av_table(t, "euclid", row_labels, rows, ((const char *[]){"q", "r", "y"}), 3);
  int old_r = phi, old_y = 0;  // phi ≡ e·0
  av_grid_set(table, 0, REMAINDER, old_r);
  av_grid_set(table, 0, MULTIPLE, old_y);
  int r = e, y = 1;  // e ≡ e·1
  av_grid_set(table, 1, REMAINDER, r);
  av_grid_set(table, 1, MULTIPLE, y);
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
    av_grid_set(table, i, QUOTIENT, q);
    av_grid_set(table, i, REMAINDER, r);
    av_grid_set(table, i, MULTIPLE, y);
  }
  // The last remainder before 0 is the common divisor, 1, so 1 ≡ e·old_y.
  av_grid_mark(table, i - 1, REMAINDER, "path");
  av_grid_mark(table, i - 1, MULTIPLE, "path");
  int d = old_y;
  if (d < 0) {
    d += phi;  // the same number modulo phi, brought into the range 0 to phi - 1
  }
  av_notef(t, "%d × %d leaves 1 when divided by %d: d = %d", e, d, phi, d);
  return d;
}

// A key: the public key is n and e; the private key is n and d.
typedef struct {
  AvGrid *table;
  int n, e, d;
} Key;

// Make a key. p and q must be different odd primes with a product below 2^31. If e shares a
// factor with (p - 1)(q - 1), the next odd numbers are tried.
static Key make_key(int p, int q, int e, AvTracer *t) {
  AvGrid *key = av_table(t, "key", ((const char *[]){"key"}), 1, ((const char *[]){"p", "q", "n", "φ", "e", "d"}), 6);
  av_grid_set(key, 0, P, p);
  av_grid_set(key, 0, Q, q);
  const int n = p * q;
  av_grid_set(key, 0, N, n);
  const int phi = (p - 1) * (q - 1);  // how many numbers below n share no factor with n
  av_grid_set(key, 0, PHI, phi);
  av_notef(t, "For every m below n and every k, m to the power k·%d + 1 leaves m when divided by n", phi);
  int common = gcd(e, phi);
  while (common != 1) {
    av_notef(t, "%d and %d share the factor %d, so %d has no inverse modulo %d: try %d", e, phi, common, e, phi, e + 2);
    e += 2;
    common = gcd(e, phi);
  }
  av_grid_set(key, 0, E, e);
  const int d = inverse(e, phi, t);
  av_grid_set(key, 0, D, d);
  // e·d = k·phi + 1, so raising to e and then to d gives back what was there.
  const int published[] = {N, E};
  for (int k = 0; k < 2; k++) {
    av_grid_mark(key, 0, published[k], "done");
  }
  av_grid_mark(key, 0, D, "path");
  av_notef(t, "Publish n = %d and e = %d; keep d secret. Without p and q, finding d means factoring n", n, e);
  return (Key){key, n, e, d};
}

// The bits of n as they are written in binary: the most significant first.
static AvInts binary_digits(int n) {
  AvInts digits = {0};
  av_push(&digits, n % 2);
  n /= 2;
  while (n > 0) {
    av_push(&digits, n % 2);
    n /= 2;
  }
  for (int lo = 0, hi = digits.len - 1; lo < hi; lo++, hi--) {
    int swap = digits.items[lo];
    digits.items[lo] = digits.items[hi];
    digits.items[hi] = swap;
  }
  return digits;
}

// Return base to the power exponent, modulo modulus, squaring once for each bit of the exponent.
// The modulus must be below 2^31, so that every product is below 2^62.
static int power_mod(int base, int exponent, int modulus, const char *name, AvTracer *t) {
  const AvInts digits = binary_digits(exponent);
  const char **places = AV_NEW(const char *, digits.len);  // the bit under k is worth 2^k
  for (int k = digits.len - 1; k >= 0; k--) {
    places[digits.len - 1 - k] = av_format("%d", k);
  }
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  av_json_push(values, av_int_list(digits.items, digits.len));
  av_json_put(spec, "row_labels", av_str_list(&name, 1));
  av_json_put(spec, "col_labels", av_str_list(places, digits.len));
  AvGrid *bits = av_grid(t, av_format("bits of %s", name), spec);
  int64_t result = 1 % modulus;
  int64_t square = base % modulus;  // the base to the power 1, then 2, 4, 8, ...
  av_set(t, "result", av_int(result));
  av_set(t, "square", av_int(square));
  for (int i = digits.len - 1; i >= 0; i--) {  // from the least significant bit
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

static void run(const AvJson *input, AvTracer *t) {
  const int p = (int)av_get_int(input, "p");
  const int q = (int)av_get_int(input, "q");
  Key key = make_key(p, q, (int)av_get_int(input, "e"), t);
  if (av_has(input, "message")) {
    const int message = (int)av_get_int(input, "message");
    av_set(t, "message", av_int(message));
    av_notef(t, "Encrypt %d: raise it to the power e = %d, modulo n. Anyone with the public key can", message, key.e);
    av_grid_get(key.table, 0, E);
    const int cipher = power_mod(message, key.e, key.n, "e", t);
    av_set(t, "ciphertext", av_int(cipher));
    av_notef(t, "Decrypt %d: raise it to the power d = %d, modulo n. Only the holder of d can", cipher, key.d);
    av_grid_get(key.table, 0, D);
    const int plain = power_mod(cipher, key.d, key.n, "d", t);
    av_set(t, "decrypted", av_int(plain));
    av_notef(t, "%d to the power e·d is %d again, modulo n: the message is back", message, plain);
  } else {
    const int digest = (int)av_get_int(input, "digest");
    av_set(t, "digest", av_int(digest));
    av_notef(t, "Sign %d: raise it to the power d = %d, modulo n. Only the holder of d can", digest, key.d);
    av_grid_get(key.table, 0, D);
    const int signature = power_mod(digest, key.d, key.n, "d", t);
    av_set(t, "signature", av_int(signature));
    av_notef(t, "Check %d: raise it to the power e = %d, modulo n. Anyone with the public key can", signature, key.e);
    av_grid_get(key.table, 0, E);
    const int check = power_mod(signature, key.e, key.n, "e", t);
    av_set(t, "checked", av_int(check));
    if (check == digest) {
      av_notef(t, "The check gives %d back: the signature was made with d", digest);
    } else {
      av_notef(t, "The check gives %d, not %d: the signature is not valid", check, digest);
    }
  }
}

ALGOVIZ_TOPIC("mathematics/rsa", run);
