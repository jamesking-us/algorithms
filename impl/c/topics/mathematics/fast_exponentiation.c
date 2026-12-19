// Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time.
#include "algoviz/topic.h"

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

// Return base to the power exponent, modulo modulus. The modulus must be below 2^31.
static int power_mod(int base, int exponent, int modulus, AvTracer *t) {
  AvInts digits = binary_digits(exponent);
  AvArray *bits = av_array(t, "bits", digits.items, digits.len);
  // Two numbers below 2^31 have a product below 2^62, which 64 bits hold.
  int64_t result = 1 % modulus;
  int64_t square = base % modulus;  // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
  int multiplications = 0;
  av_set(t, "result", av_int(result));
  av_set(t, "square", av_int(square));
  for (int i = av_array_size(bits) - 1; i >= 0; i--) {  // from the least significant bit
    av_array_range(bits, "bits left", 0, i);
    if (av_array_get(bits, i) == 1) {
      result = result * square % modulus;  // this power of two is part of the exponent
      multiplications++;
      av_array_mark(bits, i, "path");
      av_set(t, "result", av_int(result));
    }
    if (i > 0) {  // after the last bit, another square would never be used
      square = square * square % modulus;
      multiplications++;
      av_set(t, "square", av_int(square));
    }
  }
  av_array_range(bits, "bits left", 0, -1);
  av_set(t, "multiplications", av_int(multiplications));
  av_notef(t, "Multiplying by the base one step at a time would take %d multiplications", exponent - 1 > 0 ? exponent - 1 : 0);
  return (int)result;
}

static void run(const AvJson *input, AvTracer *t) {
  power_mod((int)av_get_int(input, "base"), (int)av_get_int(input, "exponent"), (int)av_get_int(input, "modulus"), t);
}

ALGOVIZ_TOPIC("mathematics/fast-exponentiation", run);
