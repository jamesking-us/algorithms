// Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return dictionary words that, written one after another, spell s, or nothing if no words do.
std::optional<std::vector<std::string>> word_break(const std::string& s, const std::vector<std::string>& words,
                                                   Tracer& t) {
  const int n = static_cast<int>(s.size());
  const int count = static_cast<int>(words.size());
  TracedText text = t.text("text", s);
  // Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
  std::vector<std::string> row_labels{"split"};
  row_labels.insert(row_labels.end(), words.begin(), words.end());
  std::vector<std::string> col_labels{""};
  for (char ch : s) {
    col_labels.emplace_back(1, ch);
  }
  TracedGrid dp = t.table("dp", row_labels, col_labels);
  dp.set(0, 0, 1);  // the empty prefix needs no words

  for (int end = 1; end <= n; end++) {
    int splits = 0;
    for (int k = 0; k < count; k++) {
      const std::string& word = words[static_cast<std::size_t>(k)];
      int begin = end - static_cast<int>(word.size());
      if (begin < 0) {
        continue;  // the word is longer than the prefix
      }
      text.range("word", begin, end - 1);
      if (s.compare(static_cast<std::size_t>(begin), word.size(), word) == 0) {
        int before = dp.get(0, begin);  // can the text before this word be split?
        dp.set(k + 1, end, before);
        if (before == 1) {
          splits = 1;
        }
      }
    }
    dp.set(0, end, splits);
  }
  text.range("word", 1, 0);

  if (dp.value(0, n) == 0) {
    t.note("No split into dictionary words covers the whole text");
    return std::nullopt;
  }

  // Walk back from the end: a 1 in a word's row says that word can end the split there.
  std::vector<std::string> sentence;
  int end = n;
  dp.mark(0, end, "path");
  while (end > 0) {
    int k = 0;
    while (dp.value(k + 1, end) != 1) {
      k++;
    }
    dp.mark(k + 1, end, "path");
    int begin = end - static_cast<int>(words[static_cast<std::size_t>(k)].size());
    text.range("word", begin, end - 1);
    sentence.push_back(words[static_cast<std::size_t>(k)]);
    end = begin;
    dp.mark(0, end, "path");
  }
  text.range("word", 1, 0);
  std::reverse(sentence.begin(), sentence.end());
  std::string joined;
  for (std::size_t k = 0; k < sentence.size(); k++) {
    joined += (k == 0 ? "" : " ") + sentence[k];
  }
  t.set("words", joined);
  return sentence;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> words;
  for (const Json& word : input["words"].as_array()) {
    words.push_back(word.as_string());
  }
  word_break(input["text"].as_string(), words, t);
}

ALGOVIZ_TOPIC("dynamic-programming/word-break", run)

}  // namespace
