// Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges.
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum { LEFT, RIGHT, COUNT };  // the rows of the pair table: one column for each pair
enum { TOKEN, FROM_LEFT, FROM_RIGHT };  // the rows of the vocabulary: one column for each token id
const int UNKNOWN = -1;  // the id of a symbol the vocabulary does not have

using Symbols = std::vector<std::string>;
using Pair = std::pair<std::string, std::string>;

// The place of an item in a list, or -1.
template <typename T>
int index_of(const std::vector<T>& items, const T& item) {
  const auto found = std::find(items.begin(), items.end(), item);
  return found == items.end() ? -1 : static_cast<int>(found - items.begin());
}

// A table of short texts that rewrites only the cells whose content changes.
class Sheet {
 public:
  explicit Sheet(TracedGrid& table)
      : table(table), shown_(static_cast<std::size_t>(table.rows()), Symbols(static_cast<std::size_t>(table.cols()))) {}

  void write(int r, int c, const std::string& text) {
    if (shown_[r][c] == text) return;
    shown_[r][c] = text;
    if (text.empty()) {
      table.clear(r, c);
    } else {
      table.set_text(r, c, text);
    }
  }

  // Show `symbols` from the left of row `r` and empty the cells after them.
  void write_row(int r, const Symbols& symbols) {
    for (int c = 0; c < table.cols(); c++) write(r, c, c < static_cast<int>(symbols.size()) ? symbols[c] : "");
  }

  TracedGrid& table;

 private:
  std::vector<Symbols> shown_;
};

// The words of a text: the stretches between spaces.
Symbols split_words(const std::string& text) {
  Symbols words;
  std::string word;
  for (char ch : text) {
    if (ch != ' ') {
      word += ch;
    } else if (!word.empty()) {
      words.push_back(word);
      word.clear();
    }
  }
  if (!word.empty()) words.push_back(word);
  return words;
}

// A word as its characters, each a symbol of its own.
Symbols characters(const std::string& word) {
  Symbols symbols;
  for (char ch : word) symbols.emplace_back(1, ch);
  return symbols;
}

// Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.
//
// A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
std::pair<std::vector<Pair>, std::vector<int>> count_pairs(const std::vector<Symbols>& words,
                                                           const std::vector<int>& counts) {
  std::vector<Pair> pairs;
  std::vector<int> totals;
  for (std::size_t w = 0; w < words.size(); w++) {
    const Symbols& symbols = words[w];
    for (std::size_t i = 0; i + 1 < symbols.size(); i++) {
      const Pair pair(symbols[i], symbols[i + 1]);
      if (index_of(pairs, pair) < 0) {
        pairs.push_back(pair);
        totals.push_back(0);
      }
      totals[index_of(pairs, pair)] += counts[w];
    }
  }
  return {pairs, totals};
}

// Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left.
Symbols merge(const Symbols& symbols, const std::string& left, const std::string& right) {
  Symbols merged;
  std::size_t i = 0;
  while (i < symbols.size()) {
    if (i + 1 < symbols.size() && symbols[i] == left && symbols[i + 1] == right) {
      merged.push_back(left + right);
      i += 2;
    } else {
      merged.push_back(symbols[i]);
      i += 1;
    }
  }
  return merged;
}

// Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
//
// `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
// adds its new symbol to `tokens`, so a token's id is its place in that list.
std::vector<Pair> train(std::vector<Symbols>& words, const std::vector<int>& counts, int limit, Symbols& tokens,
                        Sheet& word_sheet, Sheet& pair_sheet, TracedGrid& vocabulary, Tracer& t) {
  std::vector<Pair> merges;
  while (static_cast<int>(merges.size()) < limit) {
    const auto [pairs, totals] = count_pairs(words, counts);
    const int found = static_cast<int>(pairs.size());
    for (int k = 0; k < pair_sheet.table.cols(); k++) {
      pair_sheet.write(LEFT, k, k < found ? pairs[k].first : "");
      pair_sheet.write(RIGHT, k, k < found ? pairs[k].second : "");
      pair_sheet.write(COUNT, k, k < found ? std::to_string(totals[k]) : "");
    }
    if (found == 0) {
      t.note("Every word is one token: there is no pair left to merge");
      break;
    }
    int best = 0;  // the most frequent pair; of several equally frequent, the one met first
    for (int k = 1; k < found; k++) {
      if (totals[k] > totals[best]) best = k;
    }
    const std::string left = pairs[best].first;
    const std::string right = pairs[best].second;
    pair_sheet.table.mark(COUNT, best, "pivot");
    merges.emplace_back(left, right);
    t.set("merges", static_cast<int>(merges.size()));
    const int token = static_cast<int>(tokens.size());
    tokens.push_back(left + right);
    vocabulary.set_text(TOKEN, token, left + right);
    vocabulary.set_text(FROM_LEFT, token, left);
    vocabulary.set_text(FROM_RIGHT, token, right);
    for (std::size_t w = 0; w < words.size(); w++) {
      words[w] = merge(words[w], left, right);
      word_sheet.write_row(static_cast<int>(w), words[w]);
    }
    pair_sheet.table.mark(COUNT, best, "idle");
  }
  return merges;
}

// Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.
//
// `base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
std::vector<int> encode(const Symbols& text, const std::vector<Pair>& merges, const Symbols& tokens, int base,
                        Sheet& sheet, TracedGrid& vocabulary, TracedList& ids, Tracer& t) {
  std::vector<Symbols> words;
  for (const std::string& word : text) words.push_back(characters(word));
  for (std::size_t w = 0; w < words.size(); w++) sheet.write_row(static_cast<int>(w), words[w]);
  for (int m = 0; m < static_cast<int>(merges.size()); m++) {
    const auto& [left, right] = merges[m];
    vocabulary.mark(TOKEN, base + m, "active");
    bool used = false;
    for (std::size_t w = 0; w < words.size(); w++) {
      const Symbols merged = merge(words[w], left, right);
      if (merged.size() < words[w].size()) {
        used = true;
        words[w] = merged;
        sheet.write_row(static_cast<int>(w), merged);
      }
    }
    vocabulary.mark(TOKEN, base + m, used ? "visited" : "idle");
  }
  std::vector<int> encoded;
  for (std::size_t w = 0; w < words.size(); w++) {
    std::string parts;
    for (std::size_t c = 0; c < words[w].size(); c++) {
      const int token = index_of(tokens, words[w][c]);
      if (token == UNKNOWN) {
        sheet.table.mark(static_cast<int>(w), static_cast<int>(c), "rejected");  // a character the training text never had
      }
      ids.append(token);
      encoded.push_back(token);
      parts += (c == 0 ? "" : " + ") + words[w][c];
    }
    t.note(text[w] + " = " + parts);
  }
  return encoded;
}

// The labels 1, 2, ... (or 0, 1, ... if `first` is 0) for the columns of a table.
std::vector<std::string> numbered(int count, int first = 1) {
  std::vector<std::string> labels;
  for (int k = 0; k < count; k++) labels.push_back(std::to_string(k + first));
  return labels;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Most frequent pair");
  t.legend("active", "Merge being applied");
  t.legend("visited", "Merge used");
  t.legend("rejected", "Not in the vocabulary");
  // The corpus as its distinct words, each with the number of times it occurs.
  Symbols distinct;
  std::vector<int> counts;
  for (const std::string& word : split_words(input["corpus"].as_string())) {
    if (index_of(distinct, word) < 0) {
      distinct.push_back(word);
      counts.push_back(0);
    }
    counts[index_of(distinct, word)] += 1;
  }
  std::vector<Symbols> words;
  for (const std::string& word : distinct) words.push_back(characters(word));
  const int limit = static_cast<int>(input["merges"].as_int());

  // The vocabulary starts as the single characters, in the order they first appear.
  Symbols tokens;
  for (const Symbols& symbols : words) {
    for (const std::string& ch : symbols) {
      if (index_of(tokens, ch) < 0) tokens.push_back(ch);
    }
  }
  const int base = static_cast<int>(tokens.size());

  int longest = 0;
  int places = 0;  // the number of neighbouring pairs in the corpus: no round can have more different pairs
  Symbols labels;
  for (std::size_t w = 0; w < distinct.size(); w++) {
    longest = std::max(longest, static_cast<int>(distinct[w].size()));
    places += static_cast<int>(distinct[w].size()) - 1;
    labels.push_back(distinct[w] + " x" + std::to_string(counts[w]));
  }
  TracedGrid word_table = t.table("words", labels, numbered(longest));
  TracedGrid pair_table = t.table("pair counts", {"left", "right", "count"}, numbered(std::max(1, places)));
  TracedGrid vocabulary = t.table("vocabulary", {"token", "left", "right"}, numbered(base + limit, 0));
  Sheet word_sheet(word_table);
  Sheet pair_sheet(pair_table);
  for (std::size_t w = 0; w < words.size(); w++) word_sheet.write_row(static_cast<int>(w), words[w]);
  for (int k = 0; k < base; k++) vocabulary.set_text(TOKEN, k, tokens[k]);
  const std::vector<Pair> merges = train(words, counts, limit, tokens, word_sheet, pair_sheet, vocabulary, t);
  t.note("Training is over: " + std::to_string(base) + " characters and " + std::to_string(merges.size()) +
         " merges make " + std::to_string(tokens.size()) + " tokens");

  const Symbols text = split_words(input["encode"].as_string());
  if (text.empty()) return;
  int widest = 0;
  for (const std::string& word : text) widest = std::max(widest, static_cast<int>(word.size()));
  TracedGrid encoding = t.table("encoding", text, numbered(widest));
  TracedList ids = t.list("token ids");
  Sheet sheet(encoding);
  encode(text, merges, tokens, base, sheet, vocabulary, ids, t);
}

ALGOVIZ_TOPIC("language-models/byte-pair-encoding", run)

}  // namespace
