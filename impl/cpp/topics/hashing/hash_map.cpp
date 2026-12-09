// A hash map with separate chaining, used to count how often each word of a text occurs.
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A number computed from every letter of the word, in order.
int hash_of(const std::string& word) {
  long long h = 0;
  for (char letter : word) {
    // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
    h = (h * 31 + static_cast<unsigned char>(letter)) & 0x7fffffff;
  }
  return static_cast<int>(h);
}

// A map from words to counts.
//
// An entry stores the word's hash code as its key and the count as its value. The word
// itself is only the label shown on screen, so entries are compared by hash code.
class ChainedHashMap {
 public:
  ChainedHashMap(Tracer& t, int buckets) : t_(&t), table_(t.buckets("table", buckets)) {}

  // The count stored for a word, or nothing if the word has no entry.
  std::optional<int> get(const std::string& word) {
    int code = hash_of(word);
    int bucket = find_bucket(word, code);
    int i = position(bucket, code);
    if (i == -1) {
      t_->note("No entry for " + word);
      return std::nullopt;
    }
    return table_.value(bucket, i);
  }

  // Add one to a word's count, starting a new entry at 1. Returns the new count.
  int increment(const std::string& word) {
    int code = hash_of(word);
    int bucket = find_bucket(word, code);
    int i = position(bucket, code);
    if (i == -1) {
      table_.put(bucket, code, 1, word);
      count_++;
      return 1;
    }
    int value = table_.value(bucket, i) + 1;
    table_.set_value(bucket, i, value);
    return value;
  }

  // Every (hash code, count) pair, bucket by bucket, untraced.
  std::vector<std::pair<int, int>> to_vector() const {
    std::vector<std::pair<int, int>> entries;
    for (int bucket = 0; bucket < table_.count(); bucket++) {
      for (int i = 0; i < table_.size(bucket); i++) {
        entries.emplace_back(table_.peek_key(bucket, i), table_.value(bucket, i));
      }
    }
    return entries;
  }

  int count() const { return count_; }

 private:
  // Reduce the hash code to a bucket number and go to that bucket.
  int find_bucket(const std::string& word, int code) {
    int bucket = code % table_.count();
    std::string reduced = std::to_string(code) + " mod " + std::to_string(table_.count());
    t_->set("hash", word + ": " + reduced + " = " + std::to_string(bucket));
    table_.probe(bucket);
    return bucket;
  }

  // Where the entry with this hash code is in the bucket's chain, or -1.
  int position(int bucket, int code) {
    for (int i = 0; i < table_.size(bucket); i++) {
      if (table_.key(bucket, i) == code) {
        return i;
      }
    }
    return -1;
  }

  Tracer* t_;
  TracedBuckets table_;
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  ChainedHashMap counts(t, static_cast<int>(input["buckets"].as_int()));
  std::istringstream text(input["text"].as_string());
  std::string word;
  while (text >> word) {
    counts.increment(word);
  }
  for (const Json& lookup : input["lookups"].as_array()) {
    counts.get(lookup.as_string());
  }
}

ALGOVIZ_TOPIC("hashing/hash-map", run)

}  // namespace
