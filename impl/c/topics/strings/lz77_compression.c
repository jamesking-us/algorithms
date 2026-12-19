// LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it.
#include "algoviz/topic.h"

enum { WINDOW = 8 };  // how far back a match may start; real compressors look back tens of thousands of characters

// A token says: copy `length` characters starting `offset` back from the end of what has
// been written so far, then write the character `literal`.
typedef struct {
  int offset;
  int length;
  char literal;
} Token;

typedef AV_VEC(Token) Tokens;

// A token as it is shown in the output.
static const char *written(Token token) { return av_format("(%d,%d,%c)", token.offset, token.length, token.literal); }

static int min_int(int a, int b) { return a < b ? a : b; }
static int max_int(int a, int b) { return a > b ? a : b; }

// Turn the text into tokens, each a copy of something in the window followed by one new character.
static Tokens compress(AvText *source, AvText *output) {
  int n = av_text_size(source);
  Tokens tokens = {0};
  int position = 0;  // everything before this is encoded
  while (position < n) {
    if (position > 0) av_text_range(source, "window", max_int(0, position - WINDOW), position - 1);
    // Find the longest stretch starting in the window that repeats what starts at position.
    // It may run on past position, into the very text it is being compared with.
    int limit = n - 1 - position;  // the last character is kept back to end the token
    int best_offset = 0;
    int best_length = 0;
    for (int offset = 1; offset <= min_int(WINDOW, position); offset++) {  // nearest first, so that it wins a tie
      int length = 0;
      while (length < limit && av_text_equal(source, position - offset + length, source, position + length)) length++;
      if (length > best_length) {
        best_offset = offset;
        best_length = length;
      }
    }
    if (best_length > 0) {
      av_text_range(source, "match", position - best_offset, position - best_offset + best_length - 1);
    }
    char literal = av_text_get(source, position + best_length);
    Token token = {best_offset, best_length, literal};
    av_push(&tokens, token);
    av_text_append(output, written(token));
    for (int i = position; i <= position + best_length; i++) av_text_mark(source, i, "done");
    if (best_length > 0) av_text_range(source, "match", 0, -1);
    position += best_length + 1;
  }
  if (n > 1) av_text_range(source, "window", 0, -1);
  return tokens;
}

// Rebuild the text from the tokens.
static const char *decompress(const Tokens *tokens, AvText *output, AvText *decoded) {
  int at = 0;  // where the current token starts in the output
  for (int k = 0; k < tokens->len; k++) {
    Token token = tokens->items[k];
    int width = (int)strlen(written(token));
    av_text_range(output, "token", at, at + width - 1);
    at += width;
    for (int j = 0; j < token.length; j++) {
      // One character at a time: when length > offset this reads characters written a moment ago.
      char ch = av_text_get(decoded, av_text_size(decoded) - token.offset);
      av_text_append(decoded, av_format("%c", ch));
    }
    av_text_append(decoded, av_format("%c", token.literal));
  }
  return av_text_str(decoded);
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *source = av_text(t, "input", av_get_str(input, "text"));
  AvText *output = av_text(t, "output", "");
  Tokens tokens = compress(source, output);
  AvText *decoded = av_text(t, "decoded", "");
  decompress(&tokens, output, decoded);
}

ALGOVIZ_TOPIC("strings/lz77-compression", run);
