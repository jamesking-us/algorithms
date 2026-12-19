// Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.
#include "algoviz/topic.h"

// How many decimal digits x has. Zero has one.
static int digits(int64_t x) {
  int count = 1;
  while (x >= 10) {
    x /= 10;
    count++;
  }
  return count;
}

// Ten to the power `exponent`.
static int64_t power_of_ten(int exponent) {
  int64_t power = 1;
  for (int k = 0; k < exponent; k++) {
    power *= 10;
  }
  return power;
}

// x with a bar before its last `half` digits: 1234 with half 2 is 12|34.
static const char *split_text(int64_t x, int half) {
  return av_format("%lld|%0*lld", (long long)(x / power_of_ten(half)), half, (long long)(x % power_of_ten(half)));
}

// One multiplication, drawn as the tree of the calls it makes.
typedef struct {
  AvTracer *t;
  AvNodes *calls;
  int multiplications;  // how many products of two single digits have been needed
} Karatsuba;

// Return x times y. Neither may be negative, and both must be below 10^8.
//
// The call hangs its node under `parent`, as child number `part`.
static int64_t multiply(Karatsuba *k, int64_t x, int64_t y, AvNode *parent, const char *part) {
  if (x == 0 || y == 0) {
    return 0;  // nothing to multiply, so nothing is drawn
  }
  av_enter_with(k->t, "multiply", {"x", av_int(x)}, {"y", av_int(y)});
  const int size = digits(x) > digits(y) ? digits(x) : digits(y);
  if (size == 1) {
    AvNode *node = av_nodes_create_label(k->calls, 1, av_format("%lld×%lld", (long long)x, (long long)y));
    if (parent != NULL) {
      av_node_set_child(parent, part, node);
    }
    const int64_t product = x * y;  // the base case: one multiplication of two digits
    k->multiplications++;
    av_node_note(node, av_format("%lld", (long long)product));
    av_node_mark(node, "done");
    av_set(k->t, "multiplications", av_int(k->multiplications));
    av_exit(k->t);
    return product;
  }

  AvNode *node = av_nodes_create(k->calls, size);
  if (parent != NULL) {
    av_node_set_child(parent, part, node);
  }
  const int half = size / 2;
  const int64_t scale = power_of_ten(half);
  const int64_t a = x / scale, b = x % scale;  // x = a·scale + b
  const int64_t c = y / scale, d = y % scale;  // y = c·scale + d
  av_node_note(node, av_format("%s × %s", split_text(x, half), split_text(y, half)));
  av_node_mark(node, "active");
  const int64_t high = multiply(k, a, c, node, "1");
  const int64_t low = multiply(k, b, d, node, "2");
  // (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
  int64_t cross = multiply(k, a > b ? a - b : b - a, c > d ? c - d : d - c, node, "3");
  if ((a < b) != (c < d)) {
    cross = -cross;  // the two differences have opposite signs
  }
  const int64_t middle = high + low - cross;
  const int64_t product = high * scale * scale + middle * scale + low;
  const char *sign = cross >= 0 ? "−" : "+";
  av_notef(k->t, "%lld × %lld = %lld × %lld + (%lld + %lld %s %lld) × %lld + %lld", (long long)x, (long long)y,
           (long long)high, (long long)(scale * scale), (long long)high, (long long)low, sign,
           (long long)(cross < 0 ? -cross : cross), (long long)scale, (long long)low);
  av_node_note(node, av_format("%lld", (long long)product));
  av_node_mark(node, "done");
  av_exit(k->t);
  return product;
}

static void run(const AvJson *input, AvTracer *t) {
  const int64_t x = av_get_int(input, "x");
  const int64_t y = av_get_int(input, "y");
  av_set(t, "schoolbook multiplications", av_int(digits(x) * digits(y)));
  Karatsuba karatsuba = {t, av_nodes(t, "calls", "tree"), 0};
  const int64_t product = multiply(&karatsuba, x, y, NULL, "");
  av_set(t, "product", av_str(av_format("%lld", (long long)product)));
}

ALGOVIZ_TOPIC("recursion/karatsuba-multiplication", run);
