// Naive pattern matching: try the pattern at every position of the text, one after another.
#include "algoviz/topic.h"

static const char *joined(const AvInts *positions) {
  const char *out = "";
  for (int k = 0; k < positions->len; k++) {
    out = av_format("%s%s%d", out, out[0] == '\0' ? "" : ", ", positions->items[k]);
  }
  return out;
}

// Every position of the text at which the pattern occurs.
static AvInts find_all(AvText *text, AvText *pattern, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  AvInts found = {0};
  for (int start = 0; start + m <= n; start++) {
    av_text_align(pattern, text, start);
    int matched = 0;
    while (matched < m && av_text_equal(text, start + matched, pattern, matched)) matched++;
    if (matched == m) {
      av_push(&found, start);
      for (int i = start; i < start + m; i++) av_text_mark(text, i, "done");
      av_set(t, "matches", av_str(joined(&found)));
    }
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  AvInts found = find_all(text, pattern, t);
  if (found.len == 0) av_note(t, "The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/naive-pattern-matching", run);
