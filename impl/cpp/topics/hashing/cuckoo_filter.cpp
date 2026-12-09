// A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
// or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
// a Bloom filter it can remove a word again.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kFingerprints = 15;  // fingerprints run from 1 to 15: four bits, with 0 kept for "empty"
constexpr int kMaxKicks = 8;  // fingerprints one insert may push out before the filter counts as full

// A number computed from every letter of the word. Each multiplier gives a different function.
int hash_of(const std::string& word, int multiplier) {
  std::int64_t h = 0;
  for (char letter : word) {
    h = (h * multiplier + static_cast<unsigned char>(letter)) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return static_cast<int>(h);
}

// A hash of the fingerprint alone, so that either bucket can be found from the other.
int fingerprint_hash(int fingerprint) {
  return static_cast<int>(static_cast<std::int64_t>(fingerprint) * 2654435761LL % 4294967296LL / 65536);
}

// A multiset of words stored as fingerprints in buckets of `slots` entries each.
//
// The number of buckets must be a power of two, at least 2, so that `i xor offset(f)` always
// names another bucket and applying it twice leads back to `i`.
class CuckooFilter {
 public:
  CuckooFilter(Tracer& t, int buckets, int slots, std::uint64_t seed)
      : t_(&t), slots_(slots), prng_(seed), table_(t.buckets("filter", buckets)) {}

  int fingerprint(const std::string& word) const { return hash_of(word, 37) % kFingerprints + 1; }

  int first_bucket(const std::string& word) const { return hash_of(word, 31) % table_.count(); }

  // What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0.
  int offset(int fingerprint) const { return 1 + fingerprint_hash(fingerprint) % (table_.count() - 1); }

  // The fingerprint's other bucket, worked out from this one and the fingerprint alone.
  int other_bucket(int bucket, int fingerprint) const { return bucket ^ offset(fingerprint); }

  // Store the word's fingerprint. Returns false if the filter is already full.
  bool add(const std::string& word) {
    if (stash_ != 0) {
      t_->note("The filter is full: a fingerprint is already waiting in the stash");
      return false;
    }
    Located at = locate(word);
    int fingerprint = at.fingerprint;
    for (int bucket : {at.first, at.second}) {
      table_.probe(bucket);
      if (table_.size(bucket) < slots_) {
        table_.put(bucket, fingerprint);
        return true;
      }
    }
    // Both buckets are full: push a fingerprint out and send it to its other bucket.
    int bucket = prng_.next_int(2) == 0 ? at.first : at.second;
    for (int kick = 0; kick < kMaxKicks; kick++) {
      int victim_slot = prng_.next_int(slots_);
      int victim = table_.key(bucket, victim_slot);
      table_.remove(bucket, victim_slot);
      table_.put(bucket, fingerprint);
      fingerprint = victim;
      bucket = other_bucket(bucket, fingerprint);
      t_->note("Fingerprint " + std::to_string(fingerprint) + " is pushed out and goes to its other bucket, " +
               std::to_string(bucket));
      table_.probe(bucket);
      if (table_.size(bucket) < slots_) {
        table_.put(bucket, fingerprint);
        return true;
      }
    }
    t_->note(std::to_string(kMaxKicks) + " fingerprints moved and " + std::to_string(fingerprint) +
             " still has no room: keep it in the stash");
    stash_ = fingerprint;
    stash_bucket_ = bucket;
    t_->set("stash", std::to_string(fingerprint) + " (bucket " + std::to_string(bucket) + ")");
    return true;
  }

  // False means the word was never added. True means it probably was.
  bool might_contain(const std::string& word) {
    Located at = locate(word);
    if (find(at.first, at.fingerprint) != -1 || find(at.second, at.fingerprint) != -1) {
      t_->note(word + ": probably added, because fingerprint " + std::to_string(at.fingerprint) + " is in one of its buckets");
      return true;
    }
    if (in_stash(at)) {
      t_->note(word + ": probably added, because fingerprint " + std::to_string(at.fingerprint) + " is in the stash");
      return true;
    }
    t_->note(word + ": definitely not added, because neither bucket holds fingerprint " + std::to_string(at.fingerprint));
    return false;
  }

  // Remove one copy of the word's fingerprint. Only remove words that were added.
  bool remove(const std::string& word) {
    Located at = locate(word);
    for (int bucket : {at.first, at.second}) {
      int i = find(bucket, at.fingerprint);
      if (i != -1) {
        table_.remove(bucket, i);
        return true;
      }
    }
    if (in_stash(at)) {
      stash_ = 0;
      t_->set("stash", Json());
      return true;
    }
    return false;
  }

 private:
  struct Located {
    int fingerprint;
    int first;
    int second;
  };

  // The word's fingerprint and its two buckets, shown in the variables panel.
  Located locate(const std::string& word) {
    int fingerprint = this->fingerprint(word);
    int first = first_bucket(word);
    int second = other_bucket(first, fingerprint);
    t_->set("fingerprint", word + ": " + std::to_string(fingerprint));
    t_->set("buckets", "i1 = " + std::to_string(first) + ", i2 = " + std::to_string(first) + " xor " +
                           std::to_string(offset(fingerprint)) + " = " + std::to_string(second));
    return {fingerprint, first, second};
  }

  // Where the fingerprint is in the bucket, or -1.
  int find(int bucket, int fingerprint) {
    table_.probe(bucket);
    for (int i = 0; i < table_.size(bucket); i++) {
      if (table_.key(bucket, i) == fingerprint) {
        return i;
      }
    }
    return -1;
  }

  bool in_stash(const Located& at) const {
    return stash_ == at.fingerprint && (stash_bucket_ == at.first || stash_bucket_ == at.second);
  }

  Tracer* t_;
  int slots_;
  Prng prng_;
  TracedBuckets table_;
  int stash_ = 0;  // a fingerprint with no bucket after a failed insert; 0 when there is none
  int stash_bucket_ = 0;
};

void run(const Json& input, Tracer& t) {
  CuckooFilter words(t, static_cast<int>(input["buckets"].as_int()), static_cast<int>(input["slots"].as_int()),
                     static_cast<std::uint64_t>(input["seed"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "add") {
      words.add(word);
    } else if (name == "query") {
      words.might_contain(word);
    } else if (name == "remove") {
      words.remove(word);
    }
  }
}

ALGOVIZ_TOPIC("hashing/cuckoo-filter", run)

}  // namespace
