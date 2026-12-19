// Longest common subsequence: fill a table of answers for every pair of prefixes.
#include "algoviz/topic.h"

// One label per row or column: an empty one for the empty prefix, then each character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n + 1);
  out[0] = "";
  for (int k = 0; k < n; k++) out[k + 1] = av_format("%c", s[k]);
  return out;
}

// Return a longest string that is a subsequence of both a and b.
static char *longest_common_subsequence(const char *a, const char *b, AvTracer *t) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  AvGrid *dp = av_table(t, "dp", labels(a), n + 1, labels(b), m + 1);
  for (int i = 0; i <= n; i++) {
    av_grid_set(dp, i, 0, 0);  // an empty prefix shares nothing
  }
  for (int j = 1; j <= m; j++) {
    av_grid_set(dp, 0, j, 0);
  }

  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      if (a[i - 1] == b[j - 1]) {
        int diagonal = av_grid_get(dp, i - 1, j - 1);
        av_grid_set(dp, i, j, diagonal + 1);
      } else {
        int above = av_grid_get(dp, i - 1, j);
        int left = av_grid_get(dp, i, j - 1);
        av_grid_set(dp, i, j, above > left ? above : left);
      }
    }
  }

  // Walk back from the corner to read off one answer.
  char *result = AV_NEW(char, n + 1);
  int length = 0;
  int i = n;
  int j = m;
  while (i > 0 && j > 0) {
    if (a[i - 1] == b[j - 1]) {
      av_grid_mark(dp, i, j, "path");
      result[length++] = a[i - 1];
      i--;
      j--;
    } else if (av_grid_value(dp, i - 1, j) >= av_grid_value(dp, i, j - 1)) {
      av_grid_mark(dp, i, j, "visited");
      i--;
    } else {
      av_grid_mark(dp, i, j, "visited");
      j--;
    }
  }
  for (int lo = 0, hi = length - 1; lo < hi; lo++, hi--) {
    char ch = result[lo];
    result[lo] = result[hi];
    result[hi] = ch;
  }
  av_set(t, "answer", av_str(result));
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  longest_common_subsequence(av_get_str(input, "a"), av_get_str(input, "b"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-common-subsequence", run);
