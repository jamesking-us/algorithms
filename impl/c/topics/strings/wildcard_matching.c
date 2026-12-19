// Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?
//
// Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
// with two pointers that backs up to the last * whenever the characters disagree.
#include "algoviz/topic.h"

// An empty label, then one label per character.
static const char **labels(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n + 1);
  out[0] = "";
  for (int k = 0; k < n; k++) out[k + 1] = av_format("%c", s[k]);
  return out;
}

// Follow one way the pattern matches back from the corner, marking the cells it passes through.
static void trace_back(AvGrid *table, AvText *pattern, AvText *text) {
  int i = av_text_size(pattern);
  int j = av_text_size(text);
  av_grid_mark(table, i, j, "path");
  while (i > 0 || j > 0) {
    if (i > 0 && av_text_peek(pattern, i - 1) == '*') {
      if (j > 0 && av_grid_value(table, i, j - 1) == 1) {
        av_text_mark(text, j - 1, "visited");  // swallowed by the *
        j--;
      } else {
        i--;
      }
    } else {
      av_text_mark(text, j - 1, "done");  // matched by a letter or a ?
      i--;
      j--;
    }
    av_grid_mark(table, i, j, "path");
  }
}

// Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text.
static bool match_table(AvText *text, AvText *pattern, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  AvGrid *table = av_table(t, "matches", labels(av_text_str(pattern)), m + 1, labels(av_text_str(text)), n + 1);
  av_grid_set(table, 0, 0, 1);  // the empty pattern matches the empty text
  for (int j = 1; j <= n; j++) {
    av_grid_set(table, 0, j, 0);  // and nothing longer
  }
  for (int i = 1; i <= m; i++) {
    char p = av_text_get(pattern, i - 1);
    for (int j = 0; j <= n; j++) {
      int value;
      if (p == '*') {
        // The * matches nothing (the row above), or one more character than it did to the left.
        int above = av_grid_get(table, i - 1, j);
        if (above == 1) {
          value = 1;
        } else if (j > 0) {
          value = av_grid_get(table, i, j - 1);
        } else {
          value = 0;
        }
      } else if (j == 0) {
        value = 0;  // a ? or a letter needs a character
      } else if (p == '?' || av_text_equal(text, j - 1, pattern, i - 1)) {
        value = av_grid_get(table, i - 1, j - 1);  // this character matches: the rest must match without it
      } else {
        value = 0;
      }
      av_grid_set(table, i, j, value);
    }
  }
  bool matched = av_grid_value(table, m, n) == 1;
  if (matched) {
    trace_back(table, pattern, text);
  } else {
    av_grid_mark(table, m, n, "rejected");
  }
  return matched;
}

// Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it.
static bool match_greedy(AvText *text, AvText *pattern, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  int i = 0;          // the next character of the text
  int j = 0;          // the next character of the pattern
  int star = -1;      // where the last * seen in the pattern is, or -1
  int star_from = 0;  // where in the text that * begins
  int resume = 0;     // where in the text the pattern after the * starts: the * swallowed the characters between
  while (i < n) {
    av_text_pointer(text, "i", i);
    av_text_pointer(pattern, "j", j);
    char p = j < m ? av_text_get(pattern, j) : '\0';
    if (p == '*') {
      if (resume > star_from) {
        av_text_range(text, "star span", 0, -1);  // the earlier * is settled
      }
      star = j;  // try the * on nothing first
      star_from = i;
      resume = i;
      av_text_pointer(pattern, "star", star);
      j++;
    } else if (p != '\0' && (p == '?' || av_text_equal(text, i, pattern, j))) {
      i++;
      j++;
    } else if (star >= 0) {
      // Back up: the last * swallows one more character, and the pattern after it starts again there.
      resume++;
      av_text_range(text, "star span", star_from, resume - 1);
      i = resume;
      j = star + 1;
    } else {
      av_notef(t, "Text position %d cannot be matched and there is no * to fall back on", i);
      break;
    }
  }
  if (i == n) {
    while (j < m && av_text_get(pattern, j) == '*') {
      j++;  // a * left at the end matches nothing
    }
  }
  av_text_pointer(text, "i", -1);
  av_text_pointer(pattern, "j", j < m ? j : -1);
  return i == n && j == m;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  bool matched;
  if (strcmp(av_get_str(input, "method"), "table") == 0) {
    av_legend(t, "visited", "Swallowed by *");
    av_legend(t, "done", "Matched");
    matched = match_table(text, pattern, t);
  } else {
    matched = match_greedy(text, pattern, t);
  }
  av_set(t, "match", av_str(matched ? "yes" : "no"));
}

ALGOVIZ_TOPIC("strings/wildcard-matching", run);
