// Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
// a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
// size limit. A token here is a whitespace-separated word.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int ENDS = 0, FACT = 1;  // the two rows above the chunks

using Span = std::pair<int, int>;  // a first and a last token

// The whitespace-separated words of a text.
std::vector<std::string> split_words(const std::string& text) {
  std::vector<std::string> found;
  std::string word;
  for (char ch : text) {
    if (ch != ' ') {
      word += ch;
    } else if (!word.empty()) {
      found.push_back(word);
      word.clear();
    }
  }
  if (!word.empty()) found.push_back(word);
  return found;
}

// Chunks of `size` tokens, each starting `size - overlap` tokens after the one before.
//
// A chunk is returned as its first and last token. The last chunk may be shorter.
std::vector<Span> fixed_chunks(TracedGrid& table, int count, int size, int overlap) {
  std::vector<Span> chunks;
  const int step = size - overlap;
  int start = 0;
  while (start < count) {
    const int end = std::min(start + size, count) - 1;
    const int row = table.add_row("fixed " + std::to_string(chunks.size() + 1));
    for (int k = start; k <= end; k++) table.set(row, k, k - start + 1);  // the chunk takes one more token
    chunks.emplace_back(start, end);
    if (end == count - 1) break;
    start += step;
  }
  return chunks;
}

// The best token to end a chunk on, among tokens start..reach.
//
// That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
// failing that, `reach` itself, which cuts a sentence in two.
int last_break(const std::vector<bool>& sentence_end, const std::vector<bool>& paragraph_end, int start, int reach) {
  if (reach == static_cast<int>(sentence_end.size()) - 1) return reach;  // the rest of the document fits
  for (int k = reach; k >= start; k--) {
    if (paragraph_end[k]) return k;
  }
  for (int k = reach; k >= start; k--) {
    if (sentence_end[k]) return k;
  }
  return reach;
}

// Chunks of at most `limit` tokens that end at a paragraph or sentence end wherever one is in reach.
std::vector<Span> boundary_chunks(TracedGrid& table, const std::vector<bool>& sentence_end,
                                  const std::vector<bool>& paragraph_end, int limit) {
  std::vector<Span> chunks;
  const int count = static_cast<int>(sentence_end.size());
  int start = 0;
  while (start < count) {
    const int reach = std::min(start + limit, count) - 1;
    const int row = table.add_row("boundary " + std::to_string(chunks.size() + 1));
    for (int k = start; k <= reach; k++) table.set(row, k, k - start + 1);  // take as many tokens as the limit allows
    const int end = last_break(sentence_end, paragraph_end, start, reach);
    for (int k = reach; k > end; k--) table.clear(row, k);  // then give back the tokens after the break
    chunks.emplace_back(start, end);
    start = end + 1;
  }
  return chunks;
}

// The first and last token of the first place the phrase's words occur in a row, or (-1, -1).
Span find_phrase(const std::vector<std::string>& words, const std::vector<std::string>& phrase) {
  const int length = static_cast<int>(phrase.size());
  for (int first = 0; first + length <= static_cast<int>(words.size()); first++) {
    int matched = 0;
    while (matched < length && words[first + matched] == phrase[matched]) matched++;
    if (matched == length && matched > 0) return {first, first + matched - 1};
  }
  return {-1, -1};
}

// The first chunk that contains tokens first..last entirely, or -1 if every chunk misses some.
int holder(const std::vector<Span>& chunks, int first, int last) {
  for (int c = 0; c < static_cast<int>(chunks.size()); c++) {
    if (chunks[c].first <= first && last <= chunks[c].second) return c;
  }
  return -1;
}

// Say which chunks hold the fact, whole or in part. The chunks' rows start at row `top`.
void report(Tracer& t, TracedGrid& table, const std::string& method, int top, const std::vector<Span>& chunks, Span fact) {
  if (fact.first < 0) return;
  const int held = table.cols() - 1;
  for (int c = 0; c < static_cast<int>(chunks.size()); c++) {
    const auto [first, last] = chunks[c];
    if (first <= fact.first && fact.second <= last) {
      table.set_text(top + c, held, "all");
      table.mark(top + c, held, "done");
    } else if (first <= fact.second && fact.first <= last) {
      table.set_text(top + c, held, "part");
      table.mark(top + c, held, "rejected");
    }
  }
  const int whole = holder(chunks, fact.first, fact.second);
  if (whole >= 0) {
    t.note("The chunk " + method + " " + std::to_string(whole + 1) + " holds the whole fact");
  } else {
    t.note("The fact is cut: no " + method + " chunk holds all of it");
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> words;
  std::vector<bool> paragraph_end;
  for (const Json& paragraph : input["paragraphs"].as_array()) {
    for (const std::string& word : split_words(paragraph.as_string())) {
      words.push_back(word);
      paragraph_end.push_back(false);
    }
    if (!words.empty()) paragraph_end.back() = true;
  }
  const int count = static_cast<int>(words.size());
  std::vector<bool> sentence_end;
  for (const std::string& word : words) sentence_end.push_back(word.back() == '.' || word.back() == '!' || word.back() == '?');
  const Span fact = find_phrase(words, split_words(input["fact"].as_string()));

  std::vector<std::string> columns = words;
  columns.push_back("fact held");
  TracedGrid table = t.table("chunks", {"ends", "fact"}, columns);
  t.legend("target", "The fact");
  t.legend("done", "Holds the whole fact");
  t.legend("rejected", "Holds part of the fact");
  t.set("tokens", count);
  for (int k = 0; k < count; k++) {
    if (paragraph_end[k]) {
      table.set_text(ENDS, k, "P");
    } else if (sentence_end[k]) {
      table.set_text(ENDS, k, "S");
    }
  }
  if (fact.first >= 0) {
    for (int k = fact.first; k <= fact.second; k++) table.mark(FACT, k, "target");
  }

  const int size = static_cast<int>(input["size"].as_int());
  const int overlap = static_cast<int>(input["overlap"].as_int());
  t.set("size", size);
  t.set("overlap", overlap);
  std::vector<Span> chunks = fixed_chunks(table, count, size, overlap);
  report(t, table, "fixed", 2, chunks, fact);

  const int limit = static_cast<int>(input["limit"].as_int());
  t.set("limit", limit);
  const int top = table.rows();
  chunks = boundary_chunks(table, sentence_end, paragraph_end, limit);
  report(t, table, "boundary", top, chunks, fact);
}

ALGOVIZ_TOPIC("language-models/text-chunking", run)

}  // namespace
