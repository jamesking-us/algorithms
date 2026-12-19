// Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.
#include "algoviz/topic.h"

static const char GAP = '-';

// The two strings lined up, with '-' at the gaps.
typedef struct {
  char *top;
  char *bottom;
} Alignment;

// One label per row or column: an empty one for the empty prefix, then each character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n + 1);
  out[0] = "";
  for (int k = 0; k < n; k++) out[k + 1] = av_format("%c", s[k]);
  return out;
}

// The score of a column that holds the characters x and y.
static int pair(char x, char y, int match, int mismatch) { return x == y ? match : mismatch; }

static int max3(int a, int b, int c) {
  int m = a > b ? a : b;
  return m > c ? m : c;
}

// Reverse a string in place.
static void reverse(char *s) {
  for (int i = 0, j = (int)strlen(s) - 1; i < j; i++, j--) {
    char c = s[i];
    s[i] = s[j];
    s[j] = c;
  }
}

// Line up all of a with all of b for the highest score. Return both, padded with '-' at the gaps.
//
// A column of two equal characters scores `match`, two different ones `mismatch`, and a
// character against a gap scores `gap` (usually negative).
static Alignment needleman_wunsch(const char *a, const char *b, int match, int mismatch, int gap, AvTracer *t) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  AvGrid *score = av_table(t, "score", labels(a), n + 1, labels(b), m + 1);
  for (int i = 0; i <= n; i++) {
    av_grid_set(score, i, 0, i * gap);  // the first i characters of a, all against gaps
  }
  for (int j = 1; j <= m; j++) {
    av_grid_set(score, 0, j, j * gap);
  }

  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      const int column = pair(a[i - 1], b[j - 1], match, mismatch);
      const int diagonal = av_grid_get(score, i - 1, j - 1);  // a[i - 1] against b[j - 1]
      const int above = av_grid_get(score, i - 1, j);         // a[i - 1] against a gap
      const int left = av_grid_get(score, i, j - 1);          // b[j - 1] against a gap
      av_grid_set(score, i, j, max3(diagonal + column, above + gap, left + gap));
    }
  }
  av_set(t, "score", av_int(av_grid_value(score, n, m)));

  // Walk back from the corner, each time to a neighbour the score came from.
  Alignment out = {AV_NEW(char, n + m + 1), AV_NEW(char, n + m + 1)};
  int length = 0;
  int i = n;
  int j = m;
  av_grid_mark(score, i, j, "path");
  while (i > 0 || j > 0) {
    const int here = av_grid_value(score, i, j);
    if (i > 0 && j > 0 && here == av_grid_value(score, i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch)) {
      out.top[length] = a[i - 1];
      out.bottom[length++] = b[j - 1];
      i--;
      j--;
    } else if (i > 0 && here == av_grid_value(score, i - 1, j) + gap) {
      out.top[length] = a[i - 1];
      out.bottom[length++] = GAP;
      i--;
    } else {
      out.top[length] = GAP;
      out.bottom[length++] = b[j - 1];
      j--;
    }
    av_grid_mark(score, i, j, "path");
  }
  reverse(out.top);
  reverse(out.bottom);

  // Show the alignment, one string above the other.
  AvText *upper = av_text(t, "aligned a", out.top);
  AvText *lower = av_text(t, "aligned b", out.bottom);
  av_text_align(lower, upper, 0);
  for (int k = 0; k < length; k++) {
    if (out.top[k] == out.bottom[k]) {
      av_text_mark(upper, k, "done");
      av_text_mark(lower, k, "done");
    } else if (out.top[k] != GAP && out.bottom[k] != GAP) {
      av_text_mark(upper, k, "rejected");
      av_text_mark(lower, k, "rejected");
    }
  }
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Match");
  av_legend(t, "rejected", "Mismatch");
  needleman_wunsch(av_get_str(input, "a"), av_get_str(input, "b"), (int)av_get_int(input, "match"),
                   (int)av_get_int(input, "mismatch"), (int)av_get_int(input, "gap"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/needleman-wunsch", run);
