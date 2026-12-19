// Run-length encoding: write each run of a repeated character as its length followed by the character.
#include "algoviz/topic.h"

// Replace every run of equal characters with its length in decimal and the character.
//
// The text must not contain digits, or the decoder could not tell a count from a character.
static const char *encode(AvText *source, AvText *encoded) {
  int n = av_text_size(source);
  int start = 0;  // where the current run begins
  while (start < n) {
    char ch = av_text_get(source, start);
    int length = 1;
    while (start + length < n && av_text_equal(source, start + length, source, start)) length++;
    av_text_range(source, "run", start, start + length - 1);
    av_text_append(encoded, av_format("%d%c", length, ch));
    for (int i = start; i < start + length; i++) av_text_mark(source, i, "done");
    start += length;
  }
  if (n > 0) av_text_range(source, "run", 0, -1);
  return av_text_str(encoded);
}

// Read a count, digit by digit, then the character it applies to, and write the run out again.
static const char *decode(AvText *encoded, AvText *decoded, AvTracer *t) {
  int count = 0;
  int token = 0;  // where the current count begins
  for (int k = 0; k < av_text_size(encoded); k++) {
    char ch = av_text_get(encoded, k);
    if (ch >= '0' && ch <= '9') {
      count = count * 10 + (ch - '0');
      av_set(t, "count", av_int(count));
    } else {
      av_text_range(encoded, "token", token, k);
      char *run = AV_NEW(char, count + 1);
      memset(run, ch, (size_t)count);
      av_text_append(decoded, run);
      count = 0;
      token = k + 1;
    }
  }
  if (av_text_size(encoded) > 0) av_text_range(encoded, "token", 0, -1);
  return av_text_str(decoded);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Encoded");
  AvText *source = av_text(t, "input", av_get_str(input, "text"));
  AvText *encoded = av_text(t, "encoded", "");
  encode(source, encoded);
  AvText *decoded = av_text(t, "decoded", "");
  decode(encoded, decoded, t);
  av_set(t, "count", av_null());
  av_notef(t, "%d characters became %d", av_text_size(source), av_text_size(encoded));
}

ALGOVIZ_TOPIC("strings/run-length-encoding", run);
