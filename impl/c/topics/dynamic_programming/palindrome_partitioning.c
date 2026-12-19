// Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.
#include "algoviz/topic.h"

// One label per character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) out[k] = av_format("%c", s[k]);
  return out;
}

// Return the pieces of a split of s into palindromes that uses the fewest cuts.
static AvStrs palindrome_partitioning(const char *s, AvTracer *t) {
  const int n = (int)strlen(s);
  AvText *text = av_text(t, "text", s);
  // palindrome[i][j]: 1 if s[i..j] is a palindrome
  AvGrid *palindrome = av_table(t, "palindrome", labels(s), n, labels(s), n);
  // cuts[j]: the fewest cuts that split s[0..j] into palindromes
  AvGrid *cuts = av_table(t, "cuts", ((const char *[]){"fewest"}), 1, labels(s), n);
  int *start = AV_NEW(int, n);  // where the last piece of that best split begins

  // A substring is a palindrome when its ends match and what lies between them is one.
  for (int length = 1; length <= n; length++) {
    for (int i = 0; i + length <= n; i++) {
      int j = i + length - 1;
      if (!av_text_equal(text, i, text, j)) {
        av_grid_set(palindrome, i, j, 0);
      } else if (length <= 2) {
        av_grid_set(palindrome, i, j, 1);  // nothing lies between the ends
      } else {
        int inside = av_grid_get(palindrome, i + 1, j - 1);
        av_grid_set(palindrome, i, j, inside);
      }
    }
  }

  // The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
  for (int j = 0; j < n; j++) {
    av_text_range(text, "piece", 0, j);
    int whole = av_grid_get(palindrome, 0, j);
    if (whole == 1) {
      av_grid_set(cuts, 0, j, 0);  // the whole prefix is a palindrome: no cut needed
      continue;
    }
    int best = -1;
    for (int i = 1; i <= j; i++) {
      av_text_range(text, "piece", i, j);
      if (av_grid_get(palindrome, i, j) == 1) {
        int before = av_grid_get(cuts, 0, i - 1);
        if (best == -1 || before + 1 < best) {
          best = before + 1;
          start[j] = i;
        }
      }
    }
    av_grid_set(cuts, 0, j, best);
  }
  av_text_range(text, "piece", 1, 0);
  AvStrs pieces = {0};
  if (n == 0) {
    return pieces;
  }
  av_set(t, "fewest cuts", av_int(av_grid_value(cuts, 0, n - 1)));

  // Walk back: each step takes off the last piece of the best split.
  int j = n - 1;
  while (j >= 0) {
    int i = start[j];
    av_grid_mark(cuts, 0, j, "path");
    av_grid_mark(palindrome, i, j, "path");
    av_push(&pieces, av_format("%.*s", j - i + 1, s + i));
    j = i - 1;
  }
  for (int lo = 0, hi = pieces.len - 1; lo < hi; lo++, hi--) {
    const char *x = pieces.items[lo];
    pieces.items[lo] = pieces.items[hi];
    pieces.items[hi] = x;
  }
  const char *joined = "";
  for (int k = 0; k < pieces.len; k++) {
    joined = av_format("%s%s%s", joined, k == 0 ? "" : " | ", pieces.items[k]);
  }
  av_set(t, "pieces", av_str(joined));
  return pieces;
}

static void run(const AvJson *input, AvTracer *t) { palindrome_partitioning(av_get_str(input, "text"), t); }

ALGOVIZ_TOPIC("dynamic-programming/palindrome-partitioning", run);
