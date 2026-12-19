// Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.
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

static int min3(int a, int b, int c) {
  int m = a < b ? a : b;
  return m < c ? m : c;
}

// Reverse a string in place.
static void reverse(char *s) {
  for (int i = 0, j = (int)strlen(s) - 1; i < j; i++, j--) {
    char c = s[i];
    s[i] = s[j];
    s[j] = c;
  }
}

// Line a up with b using the fewest edits. Return both strings, padded with '-' at the gaps.
//
// A column holding two equal characters is a match and costs nothing. Two different
// characters are a replacement, a gap under a character is a deletion, and a gap above a
// character is an insertion.
static Alignment edit_distance(const char *a, const char *b, AvTracer *t) {
  const int n = (int)strlen(a);
  const int m = (int)strlen(b);
  AvGrid *dp = av_table(t, "dp", labels(a), n + 1, labels(b), m + 1);
  for (int i = 0; i <= n; i++) {
    av_grid_set(dp, i, 0, i);  // delete all i characters
  }
  for (int j = 1; j <= m; j++) {
    av_grid_set(dp, 0, j, j);  // insert all j characters
  }

  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      if (a[i - 1] == b[j - 1]) {
        int diagonal = av_grid_get(dp, i - 1, j - 1);
        av_grid_set(dp, i, j, diagonal);  // the characters match: no edit
      } else {
        int diagonal = av_grid_get(dp, i - 1, j - 1);  // replace
        int above = av_grid_get(dp, i - 1, j);  // delete
        int left = av_grid_get(dp, i, j - 1);  // insert
        av_grid_set(dp, i, j, 1 + min3(diagonal, above, left));
      }
    }
  }
  av_set(t, "distance", av_int(av_grid_value(dp, n, m)));

  // Walk back from the corner. Each step that costs an edit is on the path.
  Alignment out = {AV_NEW(char, n + m + 1), AV_NEW(char, n + m + 1)};
  int length = 0;
  int i = n;
  int j = m;
  while (i > 0 || j > 0) {
    if (i > 0 && j > 0 && a[i - 1] == b[j - 1]) {
      av_grid_mark(dp, i, j, "visited");  // match: keep the character
      out.top[length] = a[i - 1];
      out.bottom[length++] = b[j - 1];
      i--;
      j--;
    } else if (i > 0 && j > 0 && av_grid_value(dp, i, j) == av_grid_value(dp, i - 1, j - 1) + 1) {
      av_grid_mark(dp, i, j, "path");  // replace a[i - 1] with b[j - 1]
      out.top[length] = a[i - 1];
      out.bottom[length++] = b[j - 1];
      i--;
      j--;
    } else if (i > 0 && av_grid_value(dp, i, j) == av_grid_value(dp, i - 1, j) + 1) {
      av_grid_mark(dp, i, j, "path");  // delete a[i - 1]
      out.top[length] = a[i - 1];
      out.bottom[length++] = GAP;
      i--;
    } else {
      av_grid_mark(dp, i, j, "path");  // insert b[j - 1]
      out.top[length] = GAP;
      out.bottom[length++] = b[j - 1];
      j--;
    }
  }
  reverse(out.top);
  reverse(out.bottom);
  return out;
}

static void run(const AvJson *input, AvTracer *t) { edit_distance(av_get_str(input, "a"), av_get_str(input, "b"), t); }

ALGOVIZ_TOPIC("dynamic-programming/edit-distance", run);
