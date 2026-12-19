// Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.
#include "algoviz/topic.h"

// Fill the first 2^bits rows of the last `bits` columns with the Gray code of that many bits.
//
// The code for `bits` is the code for `bits - 1` with a 0 in front, followed by the same code
// in reverse order with a 1 in front.
static void reflect_and_prefix(AvGrid *codes, AvTracer *t, int bits) {
  av_enter_with(t, "gray", {"bits", av_int(bits)});
  if (bits > 0) {
    reflect_and_prefix(codes, t, bits - 1);
    const int n = av_grid_cols(codes) - 2;  // the last two columns hold numbers, not bits
    const int half = 1 << (bits - 1);
    const int low = n - bits + 1;  // the columns already filled, low..n-1
    for (int r = half; r < 2 * half; r++) {
      // Reflect: row r is a copy of the row the same distance above the middle line.
      const int mirror = 2 * half - 1 - r;
      for (int c = low; c < n; c++) {
        const int bit = av_grid_get(codes, mirror, c);
        av_grid_set(codes, r, c, bit);
      }
    }
    for (int r = 0; r < 2 * half; r++) {
      av_grid_set(codes, r, n - bits, r < half ? 0 : 1);  // prefix: 0 on the old half, 1 on the mirror
    }
  }
  av_exit(t);
}

// Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed.
static void check_with_formula(AvGrid *codes) {
  const int n = av_grid_cols(codes) - 2;
  int previous = 0;  // the code in the row above
  for (int i = 0; i < av_grid_rows(codes); i++) {
    int value = 0;
    for (int c = 0; c < n; c++) {
      const int bit = av_grid_get(codes, i, c);
      value = 2 * value + bit;
    }
    av_grid_set(codes, i, n, value);
    av_grid_set(codes, i, n + 1, i ^ (i >> 1));
    if (i > 0) {
      int changed = value ^ previous;  // a single bit: the one that differs from the row above
      int column = n - 1;
      while (changed > 1) {
        changed >>= 1;
        column--;
      }
      av_grid_mark(codes, i, column, "path");
    }
    previous = value;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const int n = (int)av_get_int(input, "bits");
  const char **rows = AV_NEW(const char *, 1 << n);
  for (int i = 0; i < (1 << n); i++) rows[i] = av_format("%d", i);
  const char **cols = AV_NEW(const char *, n + 2);
  for (int c = 0; c < n; c++) cols[c] = av_format("b%d", n - 1 - c);
  cols[n] = "code";     // the code read as a number
  cols[n + 1] = "xor";  // and i XOR (i >> 1)
  AvGrid *codes = av_table(t, "codes", rows, 1 << n, cols, n + 2);
  av_legend(t, "path", "The bit that changed");
  reflect_and_prefix(codes, t, n);
  check_with_formula(codes);
}

ALGOVIZ_TOPIC("recursion/gray-code", run);
