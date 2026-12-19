// Longest palindromic subsequence: fill a table of answers for every substring, shortest first.
#include "algoviz/topic.h"

// One label per character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) out[k] = av_format("%c", s[k]);
  return out;
}

// Return a longest subsequence of s that reads the same forwards and backwards.
static const char *longest_palindromic_subsequence(const char *s, AvTracer *t) {
  const int n = (int)strlen(s);
  AvText *text = av_text(t, "text", s);
  AvGrid *dp = av_table(t, "dp", labels(s), n, labels(s), n);  // dp[i][j]: the longest palindromic subsequence of s[i..j]
  for (int i = 0; i < n; i++) {
    av_grid_set(dp, i, i, 1);  // one character is a palindrome on its own
  }

  for (int length = 2; length <= n; length++) {
    av_set(t, "length", av_int(length));
    for (int i = 0; i + length <= n; i++) {
      int j = i + length - 1;
      av_text_range(text, "window", i, j);
      if (av_text_equal(text, i, text, j)) {
        if (length == 2) {
          av_grid_set(dp, i, j, 2);  // two equal characters with nothing between them
        } else {
          int inside = av_grid_get(dp, i + 1, j - 1);
          av_grid_set(dp, i, j, inside + 2);  // the two ends wrap the best palindrome inside
        }
      } else {
        int below = av_grid_get(dp, i + 1, j);  // leave out the first character
        int left = av_grid_get(dp, i, j - 1);   // leave out the last character
        av_grid_set(dp, i, j, below > left ? below : left);
      }
    }
  }
  av_text_range(text, "window", 1, 0);
  if (n == 0) {
    return "";
  }
  av_set(t, "longest", av_int(av_grid_value(dp, 0, n - 1)));

  // Walk back from the top right corner: matching ends are kept, other characters dropped.
  char *front = AV_NEW(char, n + 1);
  int front_length = 0;
  const char *middle = "";
  int i = 0;
  int j = n - 1;
  while (i <= j) {
    if (i == j) {
      av_grid_mark(dp, i, j, "path");
      av_text_mark(text, i, "path");
      middle = av_format("%c", s[i]);
      break;
    }
    if (s[i] == s[j]) {
      av_grid_mark(dp, i, j, "path");
      av_text_mark(text, i, "path");
      av_text_mark(text, j, "path");
      front[front_length++] = s[i];
      i++;
      j--;
    } else if (av_grid_value(dp, i + 1, j) >= av_grid_value(dp, i, j - 1)) {
      av_grid_mark(dp, i, j, "visited");
      av_text_mark(text, i, "rejected");
      i++;
    } else {
      av_grid_mark(dp, i, j, "visited");
      av_text_mark(text, j, "rejected");
      j--;
    }
  }
  char *back = AV_NEW(char, front_length + 1);
  for (int k = 0; k < front_length; k++) back[k] = front[front_length - 1 - k];
  const char *answer = av_format("%s%s%s", front, middle, back);
  av_set(t, "answer", av_str(answer));
  return answer;
}

static void run(const AvJson *input, AvTracer *t) { longest_palindromic_subsequence(av_get_str(input, "text"), t); }

ALGOVIZ_TOPIC("dynamic-programming/longest-palindromic-subsequence", run);
