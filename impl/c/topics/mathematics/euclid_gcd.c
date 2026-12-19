// Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.
#include "algoviz/topic.h"

// How many divisions the algorithm makes for a and b, so that the picture has a place for each remainder.
static int count_divisions(int a, int b) {
  int count = 0;
  while (b != 0) {
    const int remainder = a % b;
    a = b;
    b = remainder;
    count++;
  }
  return count;
}

// Return the largest number that divides both a and b. Neither may be negative.
static int gcd(int a, int b, AvTracer *t) {
  // The picture: a, then b, then every remainder. Each is the remainder of the two before it.
  int size = 2 + count_divisions(a, b);
  int *numbers = AV_NEW(int, size);
  numbers[0] = a;
  numbers[1] = b;
  AvArray *remainders = av_array(t, "remainders", numbers, size);
  int i = 1;  // remainders[i - 1] is a and remainders[i] is b
  av_array_range(remainders, "current pair", i - 1, i);
  av_set(t, "a", av_int(a));
  av_set(t, "b", av_int(b));
  while (b != 0) {
    const int remainder = a % b;  // whatever divides both a and b divides a % b too, and the other way round
    a = b;
    b = remainder;
    i++;
    av_array_set(remainders, i, b);
    av_array_range(remainders, "current pair", i - 1, i);
    av_set(t, "a", av_int(a));
    av_set(t, "b", av_int(b));
  }
  av_array_range(remainders, "current pair", 0, -1);
  av_array_mark(remainders, i - 1, "path");  // the last remainder that is not zero
  av_set(t, "gcd", av_int(a));
  return a;
}

static void run(const AvJson *input, AvTracer *t) { gcd((int)av_get_int(input, "a"), (int)av_get_int(input, "b"), t); }

ALGOVIZ_TOPIC("mathematics/euclid-gcd", run);
