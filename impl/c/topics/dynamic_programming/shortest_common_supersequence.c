// Shortest common supersequence: the shortest string that contains two strings as subsequences.
#include "algoviz/topic.h"

// One label per row or column: each character, then an empty one for the empty suffix.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n + 1);
  for (int k = 0; k < n; k++) out[k] = av_format("%c", s[k]);
  out[n] = "";
  return out;
}

// Return a shortest string that has both a and b as subsequences.
//
// Characters the two share in a longest common subsequence are written once; every other
// character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
static const char *shortest_common_supersequence(const char *a, const char *b, AvTracer *t) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  // lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
  // column stand for an empty suffix.
  AvGrid *lcs = av_table(t, "lcs", labels(a), n + 1, labels(b), m + 1);
  for (int i = 0; i <= n; i++) {
    av_grid_set(lcs, i, m, 0);
  }
  for (int j = 0; j < m; j++) {
    av_grid_set(lcs, n, j, 0);
  }
  for (int i = n - 1; i >= 0; i--) {
    for (int j = m - 1; j >= 0; j--) {
      if (a[i] == b[j]) {
        const int diagonal = av_grid_get(lcs, i + 1, j + 1);
        av_grid_set(lcs, i, j, diagonal + 1);
      } else {
        const int below = av_grid_get(lcs, i + 1, j);
        const int right = av_grid_get(lcs, i, j + 1);
        av_grid_set(lcs, i, j, below > right ? below : right);
      }
    }
  }
  av_set(t, "lcs", av_int(av_grid_value(lcs, 0, 0)));

  // Walk forward from the top-left corner, writing the supersequence as we go.
  AvText *first = av_text(t, "a", a);
  AvText *second = av_text(t, "b", b);
  AvText *out = av_text(t, "result", "");
  int i = 0;
  int j = 0;
  while (i < n || j < m) {
    av_grid_mark(lcs, i, j, "path");
    if (i < n && j < m && a[i] == b[j]) {
      av_text_append(out, av_format("%c", a[i]));  // a shared character, written once for both
      av_text_mark(out, av_text_size(out) - 1, "path");
      av_text_mark(first, i, "path");
      av_text_mark(second, j, "path");
      i++;
      j++;
    } else if (j == m || (i < n && av_grid_value(lcs, i + 1, j) >= av_grid_value(lcs, i, j + 1))) {
      av_text_append(out, av_format("%c", a[i]));  // a[i] is not in the common part that is left: write it alone
      av_text_mark(first, i, "visited");
      i++;
    } else {
      av_text_append(out, av_format("%c", b[j]));
      av_text_mark(second, j, "visited");
      j++;
    }
  }
  av_grid_mark(lcs, n, m, "path");
  av_set(t, "length", av_int(av_text_size(out)));
  return av_text_str(out);
}

static void run(const AvJson *input, AvTracer *t) {
  shortest_common_supersequence(av_get_str(input, "a"), av_get_str(input, "b"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/shortest-common-supersequence", run);
