// HyperLogLog: estimate how many different items a stream holds from a few small registers,
// each remembering the longest run of leading zeros seen among the hashes sent to it.
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kHashBits = 16;  // every item is hashed to this many bits

// A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss.
int hash_of(int item) {
  std::uint32_t h = static_cast<std::uint32_t>(item) + 0x9E3779B9u;  // unsigned arithmetic keeps 32 bits
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return static_cast<int>(h >> 16);  // the top 16 of the 32 bits
}

// A number written in binary with exactly `width` digits.
std::string bits(int value, int width) {
  std::string text;
  for (int k = width - 1; k >= 0; --k) {
    text += ((value >> k) & 1) == 1 ? "1" : "0";
  }
  return text;
}

// The constant that corrects the bias of the harmonic mean for m registers.
double alpha(int m) {
  if (m == 16) {
    return 0.673;
  }
  if (m == 32) {
    return 0.697;
  }
  if (m == 64) {
    return 0.709;
  }
  return 0.7213 / (1.0 + 1.079 / m);
}

// A counter of distinct items with 2^index_bits registers, for index_bits from 4 to 8.
class HyperLogLog {
 public:
  HyperLogLog(Tracer& t, int index_bits)
      : t_(&t),
        index_bits_(index_bits),
        rest_bits_(kHashBits - index_bits),
        registers_(t.array("registers", std::vector<int>(std::size_t{1} << index_bits, 0))) {}

  // Which register an item is sent to: the first index_bits bits of its hash.
  int register_of(int item) const { return hash_of(item) >> rest_bits_; }

  // Where the first 1 is among the remaining bits of the hash, counting from 1.
  //
  // A hash whose remaining bits are all 0 gets one more than their number.
  int rank_of(int item) const {
    int rest = hash_of(item) & ((1 << rest_bits_) - 1);
    int rank = 1;
    int probe = 1 << (rest_bits_ - 1);
    while (probe > 0 && (rest & probe) == 0) {
      rank += 1;
      probe >>= 1;
    }
    return rank;
  }

  // Whether adding the item would change a register. Untraced.
  bool raises(int item) const { return rank_of(item) > registers_.peek(register_of(item)); }

  // Take one item of the stream into account.
  void add(int item) {
    int h = hash_of(item);
    int reg = register_of(item);
    int rank = rank_of(item);
    int rest = h & ((1 << rest_bits_) - 1);
    t_->set("hash", std::to_string(item) + ": " + bits(reg, index_bits_) + " | " + bits(rest, rest_bits_));
    registers_.pointer("register", reg);
    t_->set("rank", rank);
    if (rank > registers_.get(reg)) {
      registers_.set(reg, rank);  // a register keeps the largest rank it has seen
    }
  }

  // About how many different items have been added.
  int estimate() {
    int m = registers_.size();
    double total = 0.0;  // the sum of 2^-register over all registers
    int zeros = 0;
    for (int j = 0; j < m; ++j) {
      int value = registers_.peek(j);
      total += 1.0 / (1 << value);
      if (value == 0) {
        zeros += 1;
      }
    }
    int raw = static_cast<int>(alpha(m) * m * m / total);
    t_->set("zero registers", zeros);
    t_->set("raw estimate", raw);
    int estimate = raw;
    if (raw <= 5 * m / 2 && zeros > 0) {
      // Few items and registers still untouched: counting the untouched ones is more accurate.
      estimate = static_cast<int>(m * fmath::log(static_cast<double>(m) / zeros));
      t_->note("The raw estimate " + std::to_string(raw) + " is small and " + std::to_string(zeros) + " of the " +
               std::to_string(m) + " registers are still zero: use " + std::to_string(m) + " × ln(" +
               std::to_string(m) + "/" + std::to_string(zeros) + ") instead");
    }
    t_->set("estimate", estimate);
    return estimate;
  }

 private:
  Tracer* t_;
  int index_bits_;
  int rest_bits_;
  TracedArray registers_;
};

void run(const Json& input, Tracer& t) {
  HyperLogLog counter(t, static_cast<int>(input["index_bits"].as_int()));
  int shown = static_cast<int>(input["shown"].as_int());  // this many items are shown in full; after that, only those that raise a register
  std::set<int> seen;  // the exact answer, which costs the memory the registers save
  int added = 0;
  for (const Json& stream : input["streams"].as_array()) {
    for (const Json& entry : stream.as_array()) {
      int item = static_cast<int>(entry.as_int());
      if (added == shown) {
        t.note("From here on, only the items that raise a register are shown");
      }
      bool quiet = added >= shown && !counter.raises(item);
      if (quiet) {
        t.pause();
      }
      counter.add(item);
      if (quiet) {
        t.resume();
      }
      seen.insert(item);
      added += 1;
    }
    int estimate = counter.estimate();
    t.note("After " + std::to_string(added) + " items the estimate is " + std::to_string(estimate) +
           " distinct items. The true count is " + std::to_string(seen.size()));
  }
}

ALGOVIZ_TOPIC("hashing/hyperloglog", run)

}  // namespace
