// Run-length encoding: write each run of a repeated character as its length followed by the character.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Replace every run of equal characters with its length in decimal and the character.
//
// The text must not contain digits, or the decoder could not tell a count from a character.
std::string encode(TracedText& source, TracedText& encoded) {
  int n = source.size();
  int start = 0;  // where the current run begins
  while (start < n) {
    char ch = source.get(start);
    int length = 1;
    while (start + length < n && source.equal(start + length, source, start)) length++;
    source.range("run", start, start + length - 1);
    encoded.append(std::to_string(length) + ch);
    for (int i = start; i < start + length; i++) source.mark(i, "done");
    start += length;
  }
  if (n > 0) source.range("run", 0, -1);
  return encoded.str();
}

// Read a count, digit by digit, then the character it applies to, and write the run out again.
std::string decode(TracedText& encoded, TracedText& decoded, Tracer& t) {
  int count = 0;
  int token = 0;  // where the current count begins
  for (int k = 0; k < encoded.size(); k++) {
    char ch = encoded.get(k);
    if (ch >= '0' && ch <= '9') {
      count = count * 10 + (ch - '0');
      t.set("count", count);
    } else {
      encoded.range("token", token, k);
      decoded.append(std::string(static_cast<std::size_t>(count), ch));
      count = 0;
      token = k + 1;
    }
  }
  if (encoded.size() > 0) encoded.range("token", 0, -1);
  return decoded.str();
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Encoded");
  TracedText source = t.text("input", input["text"].as_string());
  TracedText encoded = t.text("encoded", "");
  encode(source, encoded);
  TracedText decoded = t.text("decoded", "");
  decode(encoded, decoded, t);
  t.set("count", Json());
  t.note(std::to_string(source.size()) + " characters became " + std::to_string(encoded.size()));
}

ALGOVIZ_TOPIC("strings/run-length-encoding", run)

}  // namespace
