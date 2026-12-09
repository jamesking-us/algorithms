// A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
// or "probably yes", without storing the keys.
#include <array>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr std::array<int, 3> kMultipliers = {31, 37, 41};  // one hash function for each multiplier

// A number computed from every letter of the word. Each multiplier gives a different function.
int hash_of(const std::string& word, int multiplier) {
  long long h = 0;
  for (char letter : word) {
    // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
    h = (h * multiplier + static_cast<unsigned char>(letter)) & 0x7fffffff;
  }
  return static_cast<int>(h);
}

// A set of words that can be added to and asked about, but never listed or removed from.
class BloomFilter {
 public:
  BloomFilter(Tracer& t, int size) : t_(&t), bits_(t.array("bits", Json(std::vector<int>(size, 0)))) {}

  // The three bits that belong to a word: one from each hash function.
  std::array<int, 3> positions(const std::string& word) const {
    std::array<int, 3> where{};
    for (std::size_t k = 0; k < kMultipliers.size(); k++) {
      where[k] = hash_of(word, kMultipliers[k]) % bits_.size();
    }
    return where;
  }

  // Set the word's three bits.
  void add(const std::string& word) {
    for (int position : locate(word)) {
      bits_.set(position, 1);
    }
  }

  // False means the word was never added. True means it probably was.
  bool might_contain(const std::string& word) {
    for (int position : locate(word)) {
      if (bits_.get(position) == 0) {
        t_->note(word + ": definitely not added, because bit " + std::to_string(position) + " is 0");
        return false;
      }
    }
    t_->note(word + ": probably added, because all three bits are 1");
    return true;
  }

  // The bits, untraced.
  const std::vector<int>& to_vector() const { return bits_.to_vector(); }

 private:
  // Hash the word three ways and point at its three bits.
  std::array<int, 3> locate(const std::string& word) {
    std::array<int, 3> where = positions(word);
    std::string listed = std::to_string(where[0]) + ", " + std::to_string(where[1]) + ", " + std::to_string(where[2]);
    t_->set("hash", word + ": bits " + listed);
    for (std::size_t k = 0; k < where.size(); k++) {
      bits_.pointer("h" + std::to_string(k + 1), where[k]);
    }
    return where;
  }

  Tracer* t_;
  TracedArray bits_;
};

void run(const Json& input, Tracer& t) {
  BloomFilter words(t, static_cast<int>(input["bits"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "add") {
      words.add(word);
    } else if (name == "query") {
      words.might_contain(word);
    }
  }
}

ALGOVIZ_TOPIC("hashing/bloom-filter", run)

}  // namespace
