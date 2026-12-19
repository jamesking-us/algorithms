// Longest common substring: the longest run of characters that appears, unbroken, in both strings.
#include "algoviz/topic.h"

// One label per row or column: an empty one for the empty prefix, then each character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n + 1);
  out[0] = "";
  for (int k = 0; k < n; k++) out[k + 1] = av_format("%c", s[k]);
  return out;
}

// Return a longest string that is a substring of both a and b; the first found if several tie.
static const char *longest_common_substring(const char *a, const char *b, AvTracer *t) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  AvGrid *dp = av_table(t, "dp", labels(a), n + 1, labels(b), m + 1);  // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
  for (int i = 0; i <= n; i++) {
    av_grid_set(dp, i, 0, 0);  // an empty prefix ends no run
  }
  for (int j = 1; j <= m; j++) {
    av_grid_set(dp, 0, j, 0);
  }

  int best = 0;
  int best_i = 0;
  int best_j = 0;
  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      if (a[i - 1] == b[j - 1]) {
        int diagonal = av_grid_get(dp, i - 1, j - 1);
        av_grid_set(dp, i, j, diagonal + 1);  // the run ending one step back grows by this character
        if (diagonal + 1 > best) {
          if (best > 0) {
            av_grid_mark(dp, best_i, best_j, "idle");
          }
          best = diagonal + 1;
          best_i = i;
          best_j = j;
          av_grid_mark(dp, i, j, "target");
          av_set(t, "longest", av_int(best));
        }
      } else {
        av_grid_set(dp, i, j, 0);  // a mismatch breaks every run here
      }
    }
  }

  if (best == 0) {
    av_note(t, "The strings share no character, so the longest common substring is empty");
  }
  // The run is the diagonal that ends at the best cell.
  for (int k = 0; k < best; k++) {
    av_grid_mark(dp, best_i - k, best_j - k, "path");
  }
  const char *answer = av_format("%.*s", best, a + (best_i - best));
  av_set(t, "answer", av_str(answer));
  return answer;
}

static void run(const AvJson *input, AvTracer *t) {
  longest_common_substring(av_get_str(input, "a"), av_get_str(input, "b"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-common-substring", run);
