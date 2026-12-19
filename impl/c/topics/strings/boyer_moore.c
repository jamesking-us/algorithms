// Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix.
#include "algoviz/topic.h"

enum { SUFFIX = 0, SHIFT = 1 };  // the rows of the good-suffix table: one column for each position of the pattern

static const char *joined(const AvInts *positions) {
  const char *out = "";
  for (int k = 0; k < positions->len; k++) {
    out = av_format("%s%s%d", out, out[0] != '\0' ? ", " : "", positions->items[k]);
  }
  return out;
}

// The characters of the pattern, each once, in order of first appearance.
static const char *distinct_characters(const AvText *pattern) {
  char *seen = AV_NEW(char, av_text_size(pattern) + 1);
  int count = 0;
  for (int k = 0; k < av_text_size(pattern); k++) {
    if (strchr(seen, av_text_peek(pattern, k)) == NULL) seen[count++] = av_text_peek(pattern, k);
  }
  return seen;
}

// The table column for a character: its own, or the last one if the pattern does not contain it.
static int column_of(const char *alphabet, char ch) {
  const char *found = ch != '\0' ? strchr(alphabet, ch) : NULL;
  return found != NULL ? (int)(found - alphabet) : (int)strlen(alphabet);
}

// Where each character occurs last in the pattern; -1 for a character it does not contain.
static AvGrid *bad_character_table(AvText *pattern, const char *alphabet, AvTracer *t) {
  int size = (int)strlen(alphabet);
  const char **labels = AV_NEW(const char *, size + 1);
  for (int k = 0; k < size; k++) labels[k] = av_format("%c", alphabet[k]);
  labels[size] = "other";
  AvGrid *last = av_table(t, "last", ((const char *[]){"last"}), 1, labels, size + 1);
  av_grid_set(last, 0, size, -1);
  for (int k = 0; k < av_text_size(pattern); k++) {
    char ch = av_text_get(pattern, k);
    av_grid_set(last, 0, column_of(alphabet, ch), k);  // a later occurrence overwrites an earlier one
  }
  return last;
}

// How far the pattern may slide when the comparison fails at position j, after the part right of j matched.
//
// Row `suffix` holds, for each position i, the length of the longest stretch ending at i
// that is also a suffix of the pattern. Row `shift` is worked out from it.
static AvGrid *good_suffix_table(AvText *pattern, AvTracer *t) {
  int m = av_text_size(pattern);
  const char **labels = AV_NEW(const char *, m);
  for (int k = 0; k < m; k++) labels[k] = av_format("%c", av_text_str(pattern)[k]);
  AvGrid *table = av_table(t, "good suffix", ((const char *[]){"suffix", "shift"}), 2, labels, m);
  av_grid_set(table, SUFFIX, m - 1, m);
  for (int i = m - 2; i >= 0; i--) {
    int length = 0;  // compared directly; it can be done in linear time, as for the Z algorithm
    while (length <= i && av_text_equal(pattern, i - length, pattern, m - 1 - length)) length++;
    av_grid_set(table, SUFFIX, i, length);
  }

  // No other copy of the matched part: slide until the longest prefix of the pattern that is
  // also a suffix of it (a border) lines up with the end of the matched part, or past it all.
  int j = 0;
  for (int border = m - 1; border >= 0; border--) {
    if (border == 0 || av_grid_get(table, SUFFIX, border - 1) == border) {
      while (j < m - border) {  // the matched part, m - 1 - j characters, is at least as long as the border
        av_grid_set(table, SHIFT, j, m - border);
        j++;
      }
    }
  }

  // Another copy of the matched suffix ends at i: slide it under the text that matched.
  // Copies nearer the end come later and give smaller shifts, so they win.
  for (int i = 0; i < m - 1; i++) {
    int length = av_grid_get(table, SUFFIX, i);
    av_grid_set(table, SHIFT, m - 1 - length, m - 1 - i);
  }
  return table;
}

// Every position of the text at which the pattern occurs.
static AvInts find_all(AvText *text, AvText *pattern, const char *alphabet, AvGrid *last, AvGrid *good, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  AvInts found = {0};
  int start = 0;
  while (start + m <= n) {
    av_text_align(pattern, text, start);
    int j = m - 1;
    while (j >= 0 && av_text_equal(text, start + j, pattern, j)) j--;  // right to left
    if (j < 0) {
      av_push(&found, start);
      for (int i = start; i < start + m; i++) av_text_mark(text, i, "done");
      av_set(t, "matches", av_str(joined(&found)));
      start += av_grid_get(good, SHIFT, 0);
      continue;
    }
    // The text character that failed: line it up with its last occurrence in the pattern.
    char ch = av_text_get(text, start + j);
    int bad_shift = j - av_grid_get(last, 0, column_of(alphabet, ch));  // zero or negative if that occurrence is to the right
    int good_shift = av_grid_get(good, SHIFT, j);
    av_set(t, "bad character", av_int(bad_shift));
    av_set(t, "good suffix", av_int(good_shift));
    start += bad_shift > good_shift ? bad_shift : good_shift;
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  const char *alphabet = distinct_characters(pattern);
  AvGrid *last = bad_character_table(pattern, alphabet, t);
  AvGrid *good = good_suffix_table(pattern, t);
  AvInts found = find_all(text, pattern, alphabet, last, good, t);
  if (found.len == 0) av_note(t, "The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/boyer-moore", run);
