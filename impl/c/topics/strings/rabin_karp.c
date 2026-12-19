// Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.
#include "algoviz/topic.h"

enum { BASE = 256 };     // a string is read as a number with one base-256 digit per character
enum { MODULUS = 101 };  // a small prime: the hashes stay readable, and now and then two strings share one

static const char *joined(const AvInts *positions) {
  const char *out = "";
  for (int k = 0; k < positions->len; k++) {
    out = av_format("%s%s%d", out, out[0] == '\0' ? "" : ", ", positions->items[k]);
  }
  return out;
}

// The first `length` characters, read as a number in base BASE, modulo MODULUS.
static int hash_of(AvText *s, int length) {
  int value = 0;
  for (int k = 0; k < length; k++) {
    value = (value * BASE + (unsigned char)av_text_get(s, k)) % MODULUS;
  }
  return value;
}

// Every position of the text at which the pattern occurs.
static AvInts find_all(AvText *text, AvText *pattern, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  AvInts found = {0};
  if (m > n) return found;
  int high = 1;  // the weight of a window's first character: BASE^(m-1) mod MODULUS
  for (int k = 0; k < m - 1; k++) high = high * BASE % MODULUS;
  int target = hash_of(pattern, m);
  av_set(t, "pattern hash", av_int(target));
  int window = hash_of(text, m);
  int spurious = 0;
  for (int start = 0; start + m <= n; start++) {
    av_text_range(text, "window", start, start + m - 1);
    av_set(t, "window hash", av_int(window));
    if (window == target) {
      // Equal hashes only say that the strings may be equal: compare them.
      av_text_align(pattern, text, start);
      int matched = 0;
      while (matched < m && av_text_equal(text, start + matched, pattern, matched)) matched++;
      if (matched == m) {
        av_push(&found, start);
        for (int i = start; i < start + m; i++) av_text_mark(text, i, "done");
        av_set(t, "matches", av_str(joined(&found)));
      } else {
        spurious++;
        av_set(t, "spurious hits", av_int(spurious));
      }
    }
    if (start + m < n) {
      // Roll the hash: take out the character that leaves the window, bring in the next one.
      int leaving = (unsigned char)av_text_get(text, start);
      int entering = (unsigned char)av_text_get(text, start + m);
      window = (window + MODULUS - leaving * high % MODULUS) % MODULUS;
      window = (window * BASE + entering) % MODULUS;
    }
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  AvInts found = find_all(text, pattern, t);
  if (found.len == 0) av_note(t, "The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/rabin-karp", run);
