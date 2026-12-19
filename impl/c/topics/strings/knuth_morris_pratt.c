// Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.
#include "algoviz/topic.h"

static const char *joined(const AvInts *positions) {
  const char *out = "";
  for (int k = 0; k < positions->len; k++) {
    out = av_format("%s%s%d", out, out[0] == '\0' ? "" : ", ", positions->items[k]);
  }
  return out;
}

// One column label per character.
static const char **characters(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) out[k] = av_format("%c", s[k]);
  return out;
}

// For every prefix of the pattern, the length of its longest border.
//
// A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
// border AB. Entry k of the table is about the prefix that ends at pattern[k].
static AvGrid *failure_function(AvText *pattern, AvTracer *t) {
  int m = av_text_size(pattern);
  AvGrid *failure = av_table(t, "failure", ((const char *[]){"border"}), 1, characters(av_text_str(pattern)), m);
  av_grid_set(failure, 0, 0, 0);  // one character has no proper prefix
  int length = 0;  // the border of pattern[0..k-1] that pattern[k] may extend
  int k = 1;
  while (k < m) {
    if (av_text_equal(pattern, k, pattern, length)) {
      length++;
      av_grid_set(failure, 0, k, length);
      k++;
      av_text_range(pattern, "prefix", 0, length - 1);
      av_text_range(pattern, "suffix", k - length, k - 1);
    } else if (length > 0) {
      length = av_grid_get(failure, 0, length - 1);  // try the next shorter border
      av_text_range(pattern, "prefix", 0, length - 1);
      av_text_range(pattern, "suffix", k - length, k - 1);
    } else {
      av_grid_set(failure, 0, k, 0);
      k++;
    }
  }
  if (length > 0) {
    av_text_range(pattern, "prefix", 0, -1);
    av_text_range(pattern, "suffix", 0, -1);
  }
  return failure;
}

// Every position of the text at which the pattern occurs.
static AvInts find_all(AvText *text, AvText *pattern, AvGrid *failure, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  AvInts found = {0};
  int i = 0;  // the next character of the text to look at; it never moves back
  int j = 0;  // how many characters of the pattern match the text just before i
  av_text_pointer(text, "i", i);
  av_text_pointer(pattern, "j", j);
  while (n - i >= m - j) {  // the rest of the pattern still fits in the rest of the text
    av_text_align(pattern, text, i - j);
    while (j < m && av_text_equal(text, i, pattern, j)) {
      i++;
      j++;
      av_text_pointer(text, "i", i);
      av_text_pointer(pattern, "j", j);
    }
    if (j == m) {
      av_push(&found, i - m);
      for (int position = i - m; position < i; position++) av_text_mark(text, position, "done");
      av_set(t, "matches", av_str(joined(&found)));
    }
    if (j > 0) {
      j = av_grid_get(failure, 0, j - 1);  // what matched ends with a border: keep that much
      av_text_pointer(pattern, "j", j);
    } else {
      i++;  // not even the first character matched
      av_text_pointer(text, "i", i);
    }
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  AvGrid *failure = failure_function(pattern, t);
  AvInts found = find_all(text, pattern, failure, t);
  if (found.len == 0) av_note(t, "The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/knuth-morris-pratt", run);
