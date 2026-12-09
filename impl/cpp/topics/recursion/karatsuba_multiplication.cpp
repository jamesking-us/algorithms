// Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// How many decimal digits x has. Zero has one.
int digits(std::int64_t x) {
  int count = 1;
  while (x >= 10) {
    x /= 10;
    count++;
  }
  return count;
}

// Ten to the power `exponent`.
std::int64_t power_of_ten(int exponent) {
  std::int64_t power = 1;
  for (int k = 0; k < exponent; k++) {
    power *= 10;
  }
  return power;
}

// x with a bar before its last `half` digits: 1234 with half 2 is 12|34.
std::string split_text(std::int64_t x, int half) {
  const std::string low = std::to_string(x % power_of_ten(half));
  return std::to_string(x / power_of_ten(half)) + "|" + std::string(static_cast<std::size_t>(half) - low.size(), '0') +
         low;
}

// One multiplication, drawn as the tree of the calls it makes.
class Karatsuba {
 public:
  explicit Karatsuba(Tracer& t) : t_(t), calls_(t.nodes("calls", "tree")) {}

  // How many products of two single digits have been needed.
  int multiplications() const { return multiplications_; }

  // Return x times y. Neither may be negative, and both must be below 10^8.
  //
  // The call hangs its node under `parent`, as child number `part`.
  std::int64_t multiply(std::int64_t x, std::int64_t y, TracedNode* parent = nullptr, const std::string& part = "") {
    if (x == 0 || y == 0) {
      return 0;  // nothing to multiply, so nothing is drawn
    }
    t_.enter("multiply", {{"x", x}, {"y", y}});
    const int size = std::max(digits(x), digits(y));
    if (size == 1) {
      TracedNode* node = calls_.create(1, std::to_string(x) + "×" + std::to_string(y));
      if (parent != nullptr) {
        parent->set_child(part, node);
      }
      const std::int64_t product = x * y;  // the base case: one multiplication of two digits
      multiplications_++;
      node->note(std::to_string(product));
      node->mark("done");
      t_.set("multiplications", multiplications_);
      t_.exit();
      return product;
    }

    TracedNode* node = calls_.create(size);
    if (parent != nullptr) {
      parent->set_child(part, node);
    }
    const int half = size / 2;
    const std::int64_t scale = power_of_ten(half);
    const std::int64_t a = x / scale, b = x % scale;  // x = a·scale + b
    const std::int64_t c = y / scale, d = y % scale;  // y = c·scale + d
    node->note(split_text(x, half) + " × " + split_text(y, half));
    node->mark("active");
    const std::int64_t high = multiply(a, c, node, "1");
    const std::int64_t low = multiply(b, d, node, "2");
    // (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
    std::int64_t cross = multiply(std::abs(a - b), std::abs(c - d), node, "3");
    if ((a < b) != (c < d)) {
      cross = -cross;  // the two differences have opposite signs
    }
    const std::int64_t middle = high + low - cross;
    const std::int64_t product = high * scale * scale + middle * scale + low;
    const std::string sign = cross >= 0 ? "−" : "+";
    t_.note(std::to_string(x) + " × " + std::to_string(y) + " = " + std::to_string(high) + " × " +
            std::to_string(scale * scale) + " + (" + std::to_string(high) + " + " + std::to_string(low) + " " + sign +
            " " + std::to_string(std::abs(cross)) + ") × " + std::to_string(scale) + " + " + std::to_string(low));
    node->note(std::to_string(product));
    node->mark("done");
    t_.exit();
    return product;
  }

 private:
  Tracer& t_;
  TracedNodes calls_;
  int multiplications_ = 0;
};

void run(const Json& input, Tracer& t) {
  const std::int64_t x = input["x"].as_int();
  const std::int64_t y = input["y"].as_int();
  t.set("schoolbook multiplications", digits(x) * digits(y));
  Karatsuba karatsuba(t);
  const std::int64_t product = karatsuba.multiply(x, y);
  t.set("product", std::to_string(product));
}

ALGOVIZ_TOPIC("recursion/karatsuba-multiplication", run)

}  // namespace
