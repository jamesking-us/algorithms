// Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best.
#include "algoviz/topic.h"

static const char GAP = '-';

// The two stretches lined up, with '-' at the gaps.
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

static int max4(int a, int b, int c, int d) {
  int m = a > b ? a : b;
  m = m > c ? m : c;
  return m > d ? m : d;
}

// Reverse a string in place.
static void reverse(char *s) {
  for (int i = 0, j = (int)strlen(s) - 1; i < j; i++, j--) {
    char c = s[i];
    s[i] = s[j];
    s[j] = c;
  }
}

// Find a stretch of a and a stretch of b that line up for the highest score. Return both,
// padded with '-' at the gaps; both are empty if no column scores above zero.
//
// A column of two equal characters scores `match` (positive), two different ones `mismatch`,
// and a character against a gap scores `gap` (both negative).
static Alignment smith_waterman(const char *a, const char *b, int match, int mismatch, int gap, AvTracer *t) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  AvGrid *score = av_table(t, "score", labels(a), n + 1, labels(b), m + 1);
  for (int i = 0; i <= n; i++) {
    av_grid_set(score, i, 0, 0);  // an alignment may start anywhere, so nothing comes before it
  }
  for (int j = 1; j <= m; j++) {
    av_grid_set(score, 0, j, 0);
  }

  int best = 0, best_i = 0, best_j = 0;
  av_set(t, "best", av_int(best));  // an empty alignment scores zero
  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      const int column = pair(a[i - 1], b[j - 1], match, mismatch);
      const int diagonal = av_grid_get(score, i - 1, j - 1);
      const int above = av_grid_get(score, i - 1, j);
      const int left = av_grid_get(score, i, j - 1);
      const int here = max4(0, diagonal + column, above + gap, left + gap);  // 0: start afresh after this cell
      av_grid_set(score, i, j, here);
      if (here > best) {
        if (best > 0) {
          av_grid_mark(score, best_i, best_j, "idle");
        }
        best = here;
        best_i = i;
        best_j = j;
        av_grid_mark(score, i, j, "target");
        av_set(t, "best", av_int(best));
      }
    }
  }

  // Walk back from the best cell until the score falls to zero: that is where the alignment starts.
  Alignment out = {AV_NEW(char, n + m + 1), AV_NEW(char, n + m + 1)};
  int length = 0;
  int i = best_i;
  int j = best_j;
  while (av_grid_value(score, i, j) > 0) {
    av_grid_mark(score, i, j, "path");
    const int here = av_grid_value(score, i, j);
    if (here == av_grid_value(score, i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch)) {
      out.top[length] = a[i - 1];
      out.bottom[length++] = b[j - 1];
      i--;
      j--;
    } else if (here == av_grid_value(score, i - 1, j) + gap) {
      out.top[length] = a[i - 1];
      out.bottom[length++] = GAP;
      i--;
    } else {
      out.top[length] = GAP;
      out.bottom[length++] = b[j - 1];
      j--;
    }
  }
  reverse(out.top);
  reverse(out.bottom);

  // Show the alignment, one stretch above the other.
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
  smith_waterman(av_get_str(input, "a"), av_get_str(input, "b"), (int)av_get_int(input, "match"),
                 (int)av_get_int(input, "mismatch"), (int)av_get_int(input, "gap"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/smith-waterman", run);
