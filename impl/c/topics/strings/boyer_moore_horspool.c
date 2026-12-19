// Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.
#include "algoviz/topic.h"

static const char *joined(const AvInts *positions) {
  const char *out = "";
  for (int k = 0; k < positions->len; k++) {
    out = av_format("%s%s%d", out, out[0] == '\0' ? "" : ", ", positions->items[k]);
  }
  return out;
}

// The position of ch in s, or the length of s if it does not occur.
static int find_char(const char *s, char ch) {
  int k = 0;
  while (s[k] != '\0' && s[k] != ch) k++;
  return k;
}

// The characters of the pattern, each once, in order of first appearance.
static const char *distinct_characters(const AvText *pattern) {
  char *seen = AV_NEW(char, av_text_size(pattern) + 1);
  int count = 0;
  for (int k = 0; k < av_text_size(pattern); k++) {
    if (find_char(seen, av_text_peek(pattern, k)) == count) seen[count++] = av_text_peek(pattern, k);
  }
  return seen;
}

// The table column for a character: its own, or the last one if the pattern does not contain it.
static int column_of(const char *alphabet, char ch) { return find_char(alphabet, ch); }

// How far the pattern may slide when a given character of the text is under its last position.
//
// A character that occurs in the pattern, not counting the pattern's last position, slides
// the pattern until its rightmost such occurrence is under that text character. Any other
// character lets the pattern slide past it: the whole length.
static AvGrid *shift_table(AvText *pattern, const char *alphabet, AvTracer *t) {
  int m = av_text_size(pattern);
  const int size = (int)strlen(alphabet);
  const char **labels = AV_NEW(const char *, size + 1);
  for (int k = 0; k < size; k++) labels[k] = av_format("%c", alphabet[k]);
  labels[size] = "other";
  AvGrid *shift = av_table(t, "shift", ((const char *[]){"shift"}), 1, labels, size + 1);
  for (int column = 0; column < size + 1; column++) {
    av_grid_set(shift, 0, column, m);
  }
  for (int k = 0; k < m - 1; k++) {
    char ch = av_text_get(pattern, k);
    av_grid_set(shift, 0, column_of(alphabet, ch), m - 1 - k);  // a later occurrence overwrites an earlier one
  }
  return shift;
}

// Every position of the text at which the pattern occurs.
static AvInts find_all(AvText *text, AvText *pattern, const char *alphabet, AvGrid *shift, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  AvInts found = {0};
  int start = 0;
  while (start + m <= n) {
    av_text_align(pattern, text, start);
    int k = m - 1;
    while (k >= 0 && av_text_equal(text, start + k, pattern, k)) k--;  // right to left
    if (k < 0) {
      av_push(&found, start);
      for (int i = start; i < start + m; i++) av_text_mark(text, i, "done");
      av_set(t, "matches", av_str(joined(&found)));
    }
    char last = av_text_get(text, start + m - 1);  // the text character under the pattern's last position
    start += av_grid_get(shift, 0, column_of(alphabet, last));
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  const char *alphabet = distinct_characters(pattern);
  AvGrid *shift = shift_table(pattern, alphabet, t);
  AvInts found = find_all(text, pattern, alphabet, shift, t);
  if (found.len == 0) av_note(t, "The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/boyer-moore-horspool", run);
