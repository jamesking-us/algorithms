// Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Fill the first 2^bits rows of the last `bits` columns with the Gray code of that many bits.
//
// The code for `bits` is the code for `bits - 1` with a 0 in front, followed by the same code
// in reverse order with a 1 in front.
void reflect_and_prefix(TracedGrid& codes, Tracer& t, int bits) {
  t.enter("gray", {{"bits", bits}});
  if (bits > 0) {
    reflect_and_prefix(codes, t, bits - 1);
    const int n = codes.cols() - 2;  // the last two columns hold numbers, not bits
    const int half = 1 << (bits - 1);
    const int low = n - bits + 1;  // the columns already filled, low..n-1
    for (int r = half; r < 2 * half; r++) {
      // Reflect: row r is a copy of the row the same distance above the middle line.
      const int mirror = 2 * half - 1 - r;
      for (int c = low; c < n; c++) {
        const int bit = codes.get(mirror, c);
        codes.set(r, c, bit);
      }
    }
    for (int r = 0; r < 2 * half; r++) {
      codes.set(r, n - bits, r < half ? 0 : 1);  // prefix: 0 on the old half, 1 on the mirror
    }
  }
  t.exit();
}

// Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed.
void check_with_formula(TracedGrid& codes) {
  const int n = codes.cols() - 2;
  int previous = 0;  // the code in the row above
  for (int i = 0; i < codes.rows(); i++) {
    int value = 0;
    for (int c = 0; c < n; c++) {
      const int bit = codes.get(i, c);
      value = 2 * value + bit;
    }
    codes.set(i, n, value);
    codes.set(i, n + 1, i ^ (i >> 1));
    if (i > 0) {
      int changed = value ^ previous;  // a single bit: the one that differs from the row above
      int column = n - 1;
      while (changed > 1) {
        changed >>= 1;
        column--;
      }
      codes.mark(i, column, "path");
    }
    previous = value;
  }
}

void run(const Json& input, Tracer& t) {
  const int n = static_cast<int>(input["bits"].as_int());
  std::vector<std::string> rows;
  for (int i = 0; i < (1 << n); i++) rows.push_back(std::to_string(i));
  std::vector<std::string> cols;
  for (int c = 0; c < n; c++) cols.push_back("b" + std::to_string(n - 1 - c));
  cols.push_back("code");  // the code read as a number
  cols.push_back("xor");   // and i XOR (i >> 1)
  TracedGrid codes = t.table("codes", rows, cols);
  t.legend("path", "The bit that changed");
  reflect_and_prefix(codes, t, n);
  check_with_formula(codes);
}

ALGOVIZ_TOPIC("recursion/gray-code", run)

}  // namespace
