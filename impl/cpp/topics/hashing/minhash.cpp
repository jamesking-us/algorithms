// MinHash: estimate how alike two documents are from a short signature of each. For every
// hash function a signature keeps the smallest hash of the document's shingles, and two
// documents agree on it with probability equal to their Jaccard similarity.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr std::int64_t kPrime = 1009;  // hash values run from 0 to 1008
const std::string kNames = "ABCDEFGH";

std::string name_of(int d) { return std::string(1, kNames[static_cast<std::size_t>(d)]); }

// A distinct number for every shingle: its characters as digits in base 128.
std::int64_t shingle_code(const std::string& text) {
  std::int64_t code = 0;
  for (char letter : text) {
    code = code * 128 + static_cast<unsigned char>(letter);
  }
  return code;
}

// Hash function number `row`: (a * code + b) mod 1009, with a and b fixed by a formula.
int hash_value(int row, std::int64_t code) {
  std::int64_t a = 211 * (row + 1) % kPrime;
  std::int64_t b = (97 * (row + 1) + 13) % kPrime;
  return static_cast<int>((a * code + b) % kPrime);
}

// Every run of `width` consecutive characters, each once, in order of first appearance.
std::vector<std::string> shingle_set(const std::string& text, int width) {
  std::vector<std::string> found;
  for (int start = 0; start + width <= static_cast<int>(text.size()); start++) {
    std::string shingle = text.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(width));
    if (std::find(found.begin(), found.end(), shingle) == found.end()) {
      found.push_back(shingle);
    }
  }
  return found;
}

// The exact Jaccard similarity of two documents' shingle sets, as (shared, together).
std::pair<int, int> jaccard(const std::string& first, const std::string& second, int width) {
  std::vector<std::string> a = shingle_set(first, width);
  std::vector<std::string> b = shingle_set(second, width);
  int shared = 0;
  for (const std::string& shingle : a) {
    if (std::find(b.begin(), b.end(), shingle) != b.end()) {
      shared++;
    }
  }
  return {shared, static_cast<int>(a.size() + b.size()) - shared};
}

// numerator / denominator as a whole percentage, rounded half up, in integer arithmetic.
int percent(int numerator, int denominator) { return (200 * numerator + denominator) / (2 * denominator); }

std::vector<std::string> row_names(int hashes) {
  std::vector<std::string> rows;
  for (int row = 0; row < hashes; row++) {
    rows.push_back("h" + std::to_string(row + 1));
  }
  return rows;
}

std::vector<std::string> column_names(int documents) {
  std::vector<std::string> columns;
  for (int d = 0; d < documents; d++) {
    columns.push_back(name_of(d));
  }
  return columns;
}

// One text on the stage for each document, named A, B, C...
std::vector<TracedText> show_documents(Tracer& t, const std::vector<std::string>& documents) {
  std::vector<TracedText> texts;
  for (int d = 0; d < static_cast<int>(documents.size()); d++) {
    texts.push_back(t.text("document " + name_of(d), documents[static_cast<std::size_t>(d)]));
  }
  return texts;
}

// Signatures of several documents: column d of the table is the signature of document d.
class MinHash {
 public:
  MinHash(Tracer& t, const std::vector<std::string>& documents, int width, int hashes)
      : t_(&t),
        width_(width),
        hashes_(hashes),
        texts_(show_documents(t, documents)),
        signatures_(t.table("signatures", row_names(hashes), column_names(static_cast<int>(documents.size())))) {
    t.legend("done", "Agree");
    t.legend("rejected", "Differ");
  }

  // Fill column d: for each hash function, the smallest hash over the document's shingles.
  void sign(int d) {
    TracedText& text = texts_[static_cast<std::size_t>(d)];
    TracedGrid& signatures = signatures_;
    for (int start = 0; start < text.size() - width_ + 1; start++) {
      text.range("shingle", start, start + width_ - 1);
      std::string shingle = text.str().substr(static_cast<std::size_t>(start), static_cast<std::size_t>(width_));
      std::vector<int> hashes;
      std::string shown = "\"" + shingle + "\": ";
      for (int row = 0; row < hashes_; row++) {
        hashes.push_back(hash_value(row, shingle_code(shingle)));
        shown += (row > 0 ? ", " : "") + std::to_string(hashes.back());
      }
      t_->set("hashes", shown);
      for (int row = 0; row < hashes_; row++) {
        int h = hashes[static_cast<std::size_t>(row)];
        if (start == 0) {
          signatures.set(row, d, h);
        } else if (h < signatures.get(row, d)) {
          signatures.set(row, d, h);
        }
      }
    }
    text.range("shingle", 1, 0);
  }

  // In how many rows the two signatures agree. Marks each pair of cells.
  int compare(int first, int second) {
    TracedGrid& signatures = signatures_;
    int agree = 0;
    for (int row = 0; row < hashes_; row++) {
      int left = signatures.get(row, first);
      int right = signatures.get(row, second);
      std::string state = left == right ? "done" : "rejected";
      signatures.mark(row, first, state);
      signatures.mark(row, second, state);
      if (left == right) {
        agree++;
      }
    }
    return agree;
  }

  void clear_marks(int first, int second) {
    for (int row = 0; row < hashes_; row++) {
      signatures_.mark(row, first, "idle");
      signatures_.mark(row, second, "idle");
    }
  }

 private:
  Tracer* t_;
  int width_;
  int hashes_;
  std::vector<TracedText> texts_;
  TracedGrid signatures_;
};

void run(const Json& input, Tracer& t) {
  std::vector<std::string> documents;
  for (const Json& document : input["documents"].as_array()) {
    documents.push_back(document.as_string());
  }
  int width = static_cast<int>(input["shingle"].as_int());
  int hashes = static_cast<int>(input["hashes"].as_int());
  MinHash minhash(t, documents, width, hashes);
  int count = static_cast<int>(documents.size());
  for (int d = 0; d < count; d++) {
    minhash.sign(d);
  }
  int previous_first = -1;
  int previous_second = -1;
  for (int first = 0; first < count; first++) {
    for (int second = first + 1; second < count; second++) {
      if (previous_first != -1) {
        minhash.clear_marks(previous_first, previous_second);
      }
      int agree = minhash.compare(first, second);
      auto [shared, together] = jaccard(documents[static_cast<std::size_t>(first)], documents[static_cast<std::size_t>(second)], width);
      std::string pair = name_of(first) + " and " + name_of(second);
      std::string estimate = std::to_string(agree) + "/" + std::to_string(hashes) + " = " + std::to_string(percent(agree, hashes)) + "%";
      std::string truth =
          std::to_string(shared) + "/" + std::to_string(together) + " = " + std::to_string(percent(shared, together)) + "%";
      t.set(pair, "estimate " + estimate + ", true " + truth);
      t.note(pair + ": the signatures agree in " + estimate + " of rows; the shingle sets share " + truth);
      previous_first = first;
      previous_second = second;
    }
  }
}

ALGOVIZ_TOPIC("hashing/minhash", run)

}  // namespace
