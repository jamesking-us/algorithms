// Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.
#include "algoviz/topic.h"

// Write dictionary words that, written one after another, spell s to *sentence, or return false if no words do.
static bool word_break(const char *s, const char *const *words, int count, AvTracer *t, AvStrs *sentence) {
  const int n = (int)strlen(s);
  AvText *text = av_text(t, "text", s);
  // Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
  const char **row_labels = AV_NEW(const char *, count + 1);
  row_labels[0] = "split";
  for (int k = 0; k < count; k++) row_labels[k + 1] = words[k];
  const char **col_labels = AV_NEW(const char *, n + 1);
  col_labels[0] = "";
  for (int k = 0; k < n; k++) col_labels[k + 1] = av_format("%c", s[k]);
  AvGrid *dp = av_table(t, "dp", row_labels, count + 1, col_labels, n + 1);
  av_grid_set(dp, 0, 0, 1);  // the empty prefix needs no words

  for (int end = 1; end <= n; end++) {
    int splits = 0;
    for (int k = 0; k < count; k++) {
      const char *word = words[k];
      int begin = end - (int)strlen(word);
      if (begin < 0) {
        continue;  // the word is longer than the prefix
      }
      av_text_range(text, "word", begin, end - 1);
      if (strncmp(s + begin, word, strlen(word)) == 0) {
        int before = av_grid_get(dp, 0, begin);  // can the text before this word be split?
        av_grid_set(dp, k + 1, end, before);
        if (before == 1) {
          splits = 1;
        }
      }
    }
    av_grid_set(dp, 0, end, splits);
  }
  av_text_range(text, "word", 1, 0);

  if (av_grid_value(dp, 0, n) == 0) {
    av_note(t, "No split into dictionary words covers the whole text");
    return false;
  }

  // Walk back from the end: a 1 in a word's row says that word can end the split there.
  int end = n;
  av_grid_mark(dp, 0, end, "path");
  while (end > 0) {
    int k = 0;
    while (av_grid_value(dp, k + 1, end) != 1) {
      k++;
    }
    av_grid_mark(dp, k + 1, end, "path");
    int begin = end - (int)strlen(words[k]);
    av_text_range(text, "word", begin, end - 1);
    av_push(sentence, words[k]);
    end = begin;
    av_grid_mark(dp, 0, end, "path");
  }
  av_text_range(text, "word", 1, 0);
  for (int lo = 0, hi = sentence->len - 1; lo < hi; lo++, hi--) {
    const char *x = sentence->items[lo];
    sentence->items[lo] = sentence->items[hi];
    sentence->items[hi] = x;
  }
  const char *joined = "";
  for (int k = 0; k < sentence->len; k++) {
    joined = av_format("%s%s%s", joined, k == 0 ? "" : " ", sentence->items[k]);
  }
  av_set(t, "words", av_str(joined));
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *words = av_get(input, "words");
  AvStrs sentence = {0};
  word_break(av_get_str(input, "text"), av_as_strs(words), av_len(words), t, &sentence);
}

ALGOVIZ_TOPIC("dynamic-programming/word-break", run);
