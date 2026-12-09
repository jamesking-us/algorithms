// LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int WINDOW = 8;  // how far back a match may start; real compressors look back tens of thousands of characters

// A token says: copy `length` characters starting `offset` back from the end of what has
// been written so far, then write the character `literal`.
struct Token {
  int offset;
  int length;
  char literal;
};

// A token as it is shown in the output.
std::string written(const Token& token) {
  return "(" + std::to_string(token.offset) + "," + std::to_string(token.length) + "," + token.literal + ")";
}

// Turn the text into tokens, each a copy of something in the window followed by one new character.
std::vector<Token> compress(TracedText& source, TracedText& output) {
  int n = source.size();
  std::vector<Token> tokens;
  int position = 0;  // everything before this is encoded
  while (position < n) {
    if (position > 0) source.range("window", std::max(0, position - WINDOW), position - 1);
    // Find the longest stretch starting in the window that repeats what starts at position.
    // It may run on past position, into the very text it is being compared with.
    int limit = n - 1 - position;  // the last character is kept back to end the token
    int best_offset = 0;
    int best_length = 0;
    for (int offset = 1; offset <= std::min(WINDOW, position); offset++) {  // nearest first, so that it wins a tie
      int length = 0;
      while (length < limit && source.equal(position - offset + length, source, position + length)) length++;
      if (length > best_length) {
        best_offset = offset;
        best_length = length;
      }
    }
    if (best_length > 0) {
      source.range("match", position - best_offset, position - best_offset + best_length - 1);
    }
    char literal = source.get(position + best_length);
    Token token{best_offset, best_length, literal};
    tokens.push_back(token);
    output.append(written(token));
    for (int i = position; i <= position + best_length; i++) source.mark(i, "done");
    if (best_length > 0) source.range("match", 0, -1);
    position += best_length + 1;
  }
  if (n > 1) source.range("window", 0, -1);
  return tokens;
}

// Rebuild the text from the tokens.
std::string decompress(const std::vector<Token>& tokens, TracedText& output, TracedText& decoded) {
  int at = 0;  // where the current token starts in the output
  for (const Token& token : tokens) {
    int width = static_cast<int>(written(token).size());
    output.range("token", at, at + width - 1);
    at += width;
    for (int k = 0; k < token.length; k++) {
      // One character at a time: when length > offset this reads characters written a moment ago.
      char ch = decoded.get(decoded.size() - token.offset);
      decoded.append(std::string(1, ch));
    }
    decoded.append(std::string(1, token.literal));
  }
  return decoded.str();
}

void run(const Json& input, Tracer& t) {
  TracedText source = t.text("input", input["text"].as_string());
  TracedText output = t.text("output", "");
  std::vector<Token> tokens = compress(source, output);
  TracedText decoded = t.text("decoded", "");
  decompress(tokens, output, decoded);
}

ALGOVIZ_TOPIC("strings/lz77-compression", run)

}  // namespace
