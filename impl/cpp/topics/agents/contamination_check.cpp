// Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
// n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
// own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
// with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
// for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
// lookup table that stands in for a model.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::uint32_t FNV_OFFSET = 2166136261u;
const std::uint32_t FNV_PRIME = 16777619u;
const int NGRAMS = 0, FOUND = 1, SHARE = 2, FLAGGED = 3, PASSED = 4;  // the columns of the benchmark table

// The words of a text, separated by spaces.
std::vector<std::string> split_words(const std::string& text) {
  std::vector<std::string> words;
  std::size_t i = 0;
  while (i < text.size()) {
    if (text[i] == ' ') {
      i++;
      continue;
    }
    std::size_t j = i;
    while (j < text.size() && text[j] != ' ') j++;
    words.push_back(text.substr(i, j - i));
    i = j;
  }
  return words;
}

// Words first .. first + n - 1 with a space between each two: the n-gram as it is shown.
std::string run_of_words(const std::vector<std::string>& words, int first, int n) {
  std::string shown = words[static_cast<std::size_t>(first)];
  for (int k = first + 1; k < first + n; k++) shown += " " + words[static_cast<std::size_t>(k)];
  return shown;
}

// The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit.
int ngram_key(const std::vector<std::string>& words, int first, int n) {
  std::uint32_t h = FNV_OFFSET;
  for (int k = first; k < first + n; k++) {
    if (k > first) h = (h ^ 32u) * FNV_PRIME;  // the space between two words
    for (const char ch : words[static_cast<std::size_t>(k)]) h = (h ^ static_cast<unsigned char>(ch)) * FNV_PRIME;
  }
  return static_cast<int>(h & 0x7FFFFFFFu);
}

// The last four hexadecimal digits of a key, to show in the table.
std::string short_form(int key) {
  const std::string digits = "0123456789abcdef";
  std::string text;
  for (int shift = 12; shift >= 0; shift -= 4) text += digits[static_cast<std::size_t>((key >> shift) & 15)];
  return text;
}

// Where the key is in its bucket, or -1.
int position(const TracedBuckets& seen, int key) {
  const int bucket = key % seen.count();
  for (int i = 0; i < seen.size(bucket); i++) {
    if (seen.peek_key(bucket, i) == key) return i;
  }
  return -1;
}

// Put the hash of every n-gram of every document into the set. Return how many distinct ones.
int index_corpus(const std::vector<std::string>& corpus, int n, TracedBuckets& seen, Tracer& t) {
  int stored = 0;
  for (std::size_t d = 0; d < corpus.size(); d++) {
    t.set("reading", "corpus document " + std::to_string(d + 1));
    const std::vector<std::string> words = split_words(corpus[d]);
    for (int first = 0; first + n <= static_cast<int>(words.size()); first++) {
      const int key = ngram_key(words, first, n);
      if (position(seen, key) < 0) {
        t.set("n-gram", run_of_words(words, first, n));
        seen.put(key % seen.count(), key, short_form(key));
        stored++;
      }
    }
  }
  return stored;
}

struct Overlap {
  int total;  // the n-grams the item has
  int found;  // how many of them are in the set
};

// Slide a window of n words along the item and look each n-gram up.
Overlap overlap(const std::string& text, int n, TracedBuckets& seen, Tracer& t) {
  const std::vector<std::string> words = split_words(text);
  const int total = static_cast<int>(words.size()) - n + 1;
  int found = 0;
  for (int first = 0; first < total; first++) {
    const int key = ngram_key(words, first, n);
    t.set("n-gram", run_of_words(words, first, n));
    seen.probe(key % seen.count());
    const int i = position(seen, key);
    if (i >= 0) {
      seen.key(key % seen.count(), i);
      found++;
    }
  }
  return {std::max(total, 0), found};
}

// The number of the first document that contains the canary string as a word, or 0.
int find_canary(const std::vector<std::string>& corpus, const std::string& canary) {
  for (std::size_t d = 0; d < corpus.size(); d++) {
    for (const std::string& word : split_words(corpus[d])) {
      if (word == canary) return static_cast<int>(d) + 1;
    }
  }
  return 0;
}

// Score every item and flag those whose share of n-grams found is at least `threshold` percent.
std::vector<bool> check(const Json& items, int n, int threshold, TracedBuckets& seen, TracedGrid& table,
                        Tracer& t) {
  std::vector<bool> flagged;
  for (int i = 0; i < static_cast<int>(items.size()); i++) {
    t.set("reading", "benchmark item " + std::to_string(i + 1));
    const Overlap o = overlap(items[i]["text"].as_string(), n, seen, t);
    table.set(i, NGRAMS, o.total);
    table.set(i, FOUND, o.found);
    const int share = o.total > 0 ? 100 * o.found / o.total : 0;
    table.set(i, SHARE, share);
    const bool flag = o.total > 0 && 100 * o.found >= threshold * o.total;
    if (flag) {
      table.set_text(i, FLAGGED, "flag");
      table.mark(i, FLAGGED, "target");
    }
    flagged.push_back(flag);
  }
  return flagged;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Flagged: overlaps the corpus");
  t.legend("done", "Passed");
  t.legend("frontier", "The check got this item wrong");
  const int n = static_cast<int>(input["n"].as_int());
  const int threshold = static_cast<int>(input["threshold"].as_int());
  std::vector<std::string> corpus;
  for (const Json& document : input["corpus"].as_array()) corpus.push_back(document.as_string());
  const Json& items = input["items"];
  const int count = static_cast<int>(items.size());
  t.set("n", n);
  TracedBuckets seen = t.buckets("corpus n-grams", static_cast<int>(input["buckets"].as_int()));
  const int stored = index_corpus(corpus, n, seen, t);
  t.note("The corpus of " + std::to_string(corpus.size()) + " documents has " + std::to_string(stored) +
         " distinct runs of " + std::to_string(n) +
         " words. Only their hashes are kept: four digits of each are shown");
  std::vector<std::string> rows;
  for (int i = 0; i < count; i++) rows.push_back("item " + std::to_string(i + 1) + ", " + items[i]["origin"].as_string());
  TracedGrid table = t.table("benchmark", rows, {"n-grams", "found", "share %", "flagged", "passed"});
  const std::vector<bool> flagged = check(items, n, threshold, seen, table, t);

  // The stand-in's results on the items the check flagged and on the ones it calls clean.
  int flagged_count = 0;
  int flagged_passed = 0;
  int clean_passed = 0;
  int missed = 0;
  int false_flags = 0;
  for (int i = 0; i < count; i++) {
    const bool passed = items[i]["passed"].as_int() == 1;
    const bool flag = flagged[static_cast<std::size_t>(i)];
    const bool is_new = items[i]["origin"].as_string() == "new";
    table.set_text(i, PASSED, passed ? "yes" : "no");
    if (passed) table.mark(i, PASSED, "done");
    if (flag) {
      flagged_count++;
      flagged_passed += passed ? 1 : 0;
    } else {
      clean_passed += passed ? 1 : 0;
    }
    if (flag && is_new) {
      false_flags++;
      table.mark(i, FLAGGED, "frontier");
    }
    if (!flag && !is_new) {
      missed++;
      table.set_text(i, FLAGGED, "miss");
      table.mark(i, FLAGGED, "frontier");
    }
  }
  const int clean_count = count - flagged_count;
  t.set("passed, flagged items", std::to_string(flagged_passed) + " of " + std::to_string(flagged_count));
  t.set("passed, other items", std::to_string(clean_passed) + " of " + std::to_string(clean_count));
  t.set("leaked items missed", missed);
  t.set("new items flagged", false_flags);
  const std::string canary = input["canary"].as_string();
  if (!canary.empty()) {
    const int document = find_canary(corpus, canary);
    t.set("canary string", document > 0 ? "in document " + std::to_string(document) : std::string("not in the corpus"));
    if (document > 0) {
      t.note("The benchmark's canary string " + canary + " is in document " + std::to_string(document) +
             ": the benchmark file itself was collected, whatever the overlap scores say");
    }
  }
  if (flagged_count == 0) {
    t.note("No item shares " + std::to_string(threshold) + "% of its " + std::to_string(n) +
           "-word runs with the corpus. The stand-in passes " + std::to_string(clean_passed) + " of " +
           std::to_string(clean_count) + " items");
  } else {
    t.note("Flagged items: the stand-in passes " + std::to_string(flagged_passed) + " of " +
           std::to_string(flagged_count) + ". Other items: " + std::to_string(clean_passed) + " of " +
           std::to_string(clean_count) + ". The second figure is the one to report, as far as the check can be trusted");
  }
}

ALGOVIZ_TOPIC("agents/contamination-check", run)

}  // namespace
