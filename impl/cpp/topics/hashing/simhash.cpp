// SimHash: a short fingerprint of a document in which similar documents get fingerprints that
// differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
// each total is the bit.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string kNames = "ABCDEFGH";

std::string name_of(int d) { return std::string(1, kNames[static_cast<std::size_t>(d)]); }

// A number computed from every letter of the word.
std::int64_t hash_of(const std::string& word) {
  std::int64_t h = 0;
  for (char letter : word) {
    h = (h * 31 + static_cast<unsigned char>(letter)) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return h;
}

// The word's hash cut to `bits` bits: the top bits after multiplying by a constant to mix the letters.
int word_hash(const std::string& word, int bits) {
  std::uint64_t mixed = static_cast<std::uint64_t>(hash_of(word)) * 2654435761ULL % 4294967296ULL;
  return static_cast<int>(mixed >> (32 - bits));
}

// x written in `width` binary digits.
std::string binary(int x, int width) {
  std::string digits;
  for (int k = width - 1; k >= 0; k--) {
    digits += ((x >> k) & 1) == 1 ? "1" : "0";
  }
  return digits;
}

// A word of a document, where it first appears, and how often it appears: its weight.
struct Feature {
  std::string word;
  int start;
  int weight;
};

// Each different word of the document, in order of first appearance.
std::vector<Feature> features(const std::string& document) {
  std::vector<Feature> found;
  std::size_t start = 0;
  while (start <= document.size()) {
    std::size_t end = document.find(' ', start);
    if (end == std::string::npos) {
      end = document.size();
    }
    std::string word = document.substr(start, end - start);
    if (!word.empty()) {
      bool seen = false;
      for (Feature& feature : found) {
        if (feature.word == word) {
          feature.weight++;
          seen = true;
        }
      }
      if (!seen) {
        found.push_back({word, static_cast<int>(start), 1});
      }
    }
    start = end + 1;
  }
  return found;
}

std::vector<TracedText> show_documents(Tracer& t, const std::vector<std::string>& documents) {
  std::vector<TracedText> texts;
  for (int d = 0; d < static_cast<int>(documents.size()); d++) {
    texts.push_back(t.text("document " + name_of(d), documents[static_cast<std::size_t>(d)]));
  }
  return texts;
}

std::vector<std::string> row_names(int documents) {
  std::vector<std::string> rows;
  for (int d = 0; d < documents; d++) {
    rows.push_back(name_of(d) + " totals");
    rows.push_back(name_of(d));
  }
  return rows;
}

std::vector<std::string> bit_names(int bits) {
  std::vector<std::string> columns;
  for (int bit = bits - 1; bit >= 0; bit--) {
    columns.push_back(std::to_string(bit));
  }
  return columns;
}

// Fingerprints of several documents. Each has two rows in the table: the running total
// for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
// so a row reads like the binary number.
class SimHash {
 public:
  SimHash(Tracer& t, const std::vector<std::string>& documents, int bits)
      : t_(&t),
        bits_(bits),
        texts_(show_documents(t, documents)),
        table_(t.table("bits", row_names(static_cast<int>(documents.size())), bit_names(bits))) {
    t.legend("rejected", "Differ");
  }

  // Add up the words' votes on every bit, then keep the bits whose total is positive.
  int fingerprint(int d) {
    TracedText& text = texts_[static_cast<std::size_t>(d)];
    int totals = 2 * d;
    bool first = true;
    for (const Feature& feature : features(text.str())) {
      text.range("word", feature.start, feature.start + static_cast<int>(feature.word.size()) - 1);
      int h = word_hash(feature.word, bits_);
      t_->set("hash", feature.word + ": " + binary(h, bits_) + ", weight " + std::to_string(feature.weight));
      for (int c = 0; c < bits_; c++) {
        int vote = ((h >> (bits_ - 1 - c)) & 1) == 1 ? feature.weight : -feature.weight;
        if (first) {
          table_.set(totals, c, vote);
        } else {
          table_.set(totals, c, table_.value(totals, c) + vote);
        }
      }
      first = false;
    }
    text.range("word", 1, 0);
    t_->set("hash", Json());
    int fingerprint = 0;
    for (int c = 0; c < bits_; c++) {
      int bit = table_.value(totals, c) > 0 ? 1 : 0;
      table_.set(totals + 1, c, bit);
      fingerprint = fingerprint * 2 + bit;
    }
    t_->set(name_of(d), binary(fingerprint, bits_));
    return fingerprint;
  }

  // The Hamming distance: in how many bits the two fingerprints differ. Marks those bits.
  int distance(int first, int second) {
    int differ = 0;
    for (int c = 0; c < bits_; c++) {
      int a = table_.get(2 * first + 1, c);
      int b = table_.get(2 * second + 1, c);
      if (a != b) {
        table_.mark(2 * first + 1, c, "rejected");
        table_.mark(2 * second + 1, c, "rejected");
        differ++;
      }
    }
    return differ;
  }

  void clear_marks(int first, int second) {
    for (int c = 0; c < bits_; c++) {
      if (table_.value(2 * first + 1, c) != table_.value(2 * second + 1, c)) {
        table_.mark(2 * first + 1, c, "idle");
        table_.mark(2 * second + 1, c, "idle");
      }
    }
  }

 private:
  Tracer* t_;
  int bits_;
  std::vector<TracedText> texts_;
  TracedGrid table_;
};

void run(const Json& input, Tracer& t) {
  std::vector<std::string> documents;
  for (const Json& document : input["documents"].as_array()) {
    documents.push_back(document.as_string());
  }
  int bits = static_cast<int>(input["bits"].as_int());
  SimHash simhash(t, documents, bits);
  int count = static_cast<int>(documents.size());
  for (int d = 0; d < count; d++) {
    simhash.fingerprint(d);
  }
  int previous_first = -1;
  int previous_second = -1;
  for (int first = 0; first < count; first++) {
    for (int second = first + 1; second < count; second++) {
      if (previous_first != -1) {
        simhash.clear_marks(previous_first, previous_second);
      }
      int differ = simhash.distance(first, second);
      std::string pair = name_of(first) + " and " + name_of(second);
      t.set(pair, std::to_string(differ) + " of " + std::to_string(bits) + " bits differ");
      t.note(pair + ": the fingerprints differ in " + std::to_string(differ) + " of " + std::to_string(bits) + " bits");
      previous_first = first;
      previous_second = second;
    }
  }
}

ALGOVIZ_TOPIC("hashing/simhash", run)

}  // namespace
