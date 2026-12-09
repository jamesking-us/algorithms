// Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// How many divisions the algorithm makes for a and b, so that the picture has a place for each remainder.
int count_divisions(int a, int b) {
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
int gcd(int a, int b, Tracer& t) {
  // The picture: a, then b, then every remainder. Each is the remainder of the two before it.
  std::vector<int> numbers(2 + count_divisions(a, b), 0);
  numbers[0] = a;
  numbers[1] = b;
  TracedArray remainders = t.array("remainders", numbers);
  int i = 1;  // remainders[i - 1] is a and remainders[i] is b
  remainders.range("current pair", i - 1, i);
  t.set("a", a);
  t.set("b", b);
  while (b != 0) {
    const int remainder = a % b;  // whatever divides both a and b divides a % b too, and the other way round
    a = b;
    b = remainder;
    i++;
    remainders.set(i, b);
    remainders.range("current pair", i - 1, i);
    t.set("a", a);
    t.set("b", b);
  }
  remainders.range("current pair", 0, -1);
  remainders.mark(i - 1, "path");  // the last remainder that is not zero
  t.set("gcd", a);
  return a;
}

void run(const Json& input, Tracer& t) {
  gcd(static_cast<int>(input["a"].as_int()), static_cast<int>(input["b"].as_int()), t);
}

ALGOVIZ_TOPIC("mathematics/euclid-gcd", run)

}  // namespace
