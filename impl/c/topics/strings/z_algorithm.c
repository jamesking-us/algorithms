// Z algorithm: for every position of a string, how far the text from there on agrees with the string's start.
#include "algoviz/topic.h"

static const char SEPARATOR = '$';  // must occur in neither the pattern nor the text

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

// z[i] is the length of the longest stretch starting at i that is also a prefix of s.
//
// z[0] is left empty: the whole string agrees with itself and that says nothing.
static AvGrid *z_array(AvText *s, AvTracer *t) {
  int n = av_text_size(s);
  AvGrid *z = av_table(t, "z", ((const char *[]){"z"}), 1, characters(av_text_str(s)), n);
  int left = 0;  // the Z-box s[left..right] is a copy of the prefix s[0..right-left],
  int right = 0;  // and of all such copies found so far it is the one that reaches furthest right
  for (int i = 1; i < n; i++) {
    av_text_pointer(s, "i", i);
    int length = 0;
    if (i <= right) {
      // Inside the box, position i looks like position i - left of the prefix.
      int mirrored = av_grid_get(z, 0, i - left);
      if (mirrored < right - i + 1) {
        av_grid_set(z, 0, i, mirrored);  // that stretch ends inside the box: nothing to compare
        continue;
      }
      length = right - i + 1;  // it reaches the end of the box: carry on from there
    }
    while (i + length < n && av_text_equal(s, length, s, i + length)) length++;
    av_grid_set(z, 0, i, length);
    if (length > 0 && i + length - 1 > right) {
      left = i;
      right = i + length - 1;
      av_text_range(s, "box", left, right);
      av_text_range(s, "prefix", 0, right - left);
    }
  }
  return z;
}

// Every position of the text at which the pattern occurs.
static AvInts find_all(const char *text, const char *pattern, AvTracer *t) {
  int m = (int)strlen(pattern);
  AvText *s = av_text(t, "string", av_format("%s%c%s", pattern, SEPARATOR, text));
  AvGrid *z = z_array(s, t);
  AvInts found = {0};
  for (int i = m + 1; i < av_text_size(s); i++) {
    if (av_grid_value(z, 0, i) == m) {  // the whole pattern is repeated here
      av_push(&found, i - m - 1);
      for (int k = i; k < i + m; k++) av_text_mark(s, k, "done");
      av_set(t, "matches", av_str(joined(&found)));
    }
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "pattern")) {
    AvInts found = find_all(av_get_str(input, "text"), av_get_str(input, "pattern"), t);
    if (found.len == 0) av_note(t, "The pattern does not occur in the text");
  } else {
    AvText *s = av_text(t, "string", av_get_str(input, "text"));
    z_array(s, t);
  }
}

ALGOVIZ_TOPIC("strings/z-algorithm", run);
