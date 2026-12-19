// Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found.
#include "algoviz/topic.h"

static const char SEPARATOR = '#';  // any character will do: separators are only ever compared with separators

// One column label per character.
static const char **characters(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) out[i] = av_format("%c", s[i]);
  return out;
}

// The longest substring of the text that reads the same in both directions; the first, if several.
//
// The work is done on the text with a separator before, between and after its characters:
// ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
// letter or on a separator, and its radius is the length of the palindrome in the text.
static const char *longest_palindrome(const char *text, AvTracer *t) {
  int text_length = (int)strlen(text);
  char *padded = AV_NEW(char, 2 * text_length + 2);
  padded[0] = SEPARATOR;
  for (int k = 0; k < text_length; k++) {
    padded[2 * k + 1] = text[k];
    padded[2 * k + 2] = SEPARATOR;
  }
  AvText *s = av_text(t, "text", padded);
  int n = av_text_size(s);
  AvGrid *radius = av_table(t, "radius", ((const char *[]){"radius"}), 1, characters(av_text_str(s)), n);
  int centre = 0;  // of the palindromes found so far, the one that reaches furthest right
  int right = 0;   // is s[2 * centre - right .. right]
  int best = 0;    // the centre with the largest radius
  for (int i = 0; i < n; i++) {
    av_text_pointer(s, "i", i);
    int r = 0;
    if (i < right) {
      // Inside that palindrome, i is the mirror image of 2 * centre - i.
      int mirrored = av_grid_get(radius, 0, 2 * centre - i);
      if (mirrored < right - i) {
        av_grid_set(radius, 0, i, mirrored);  // the mirrored palindrome fits inside: nothing to compare
        continue;
      }
      r = right - i;  // it reaches the edge: at least this much, maybe more
    }
    while (i - r - 1 >= 0 && i + r + 1 < n && av_text_equal(s, i - r - 1, s, i + r + 1)) r++;
    av_grid_set(radius, 0, i, r);
    if (i + r > right) {
      centre = i;
      right = i + r;
      av_text_range(s, "palindrome", centre - r, right);
      av_text_pointer(s, "centre", centre);
    }
    if (r > av_grid_value(radius, 0, best)) best = i;
  }
  int length = av_grid_value(radius, 0, best);
  for (int k = best - length + 1; k < best + length; k += 2) {  // the letters between the separators
    av_text_mark(s, k, "path");
  }
  int start = (best - length) / 2;  // back from positions with separators to positions in the text
  const char *answer = av_format("%.*s", length, text + start);
  av_set(t, "longest palindrome", av_str(answer));
  return answer;
}

static void run(const AvJson *input, AvTracer *t) { longest_palindrome(av_get_str(input, "text"), t); }

ALGOVIZ_TOPIC("strings/manacher", run);
