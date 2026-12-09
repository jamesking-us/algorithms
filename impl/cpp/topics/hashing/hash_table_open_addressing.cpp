// A hash table with open addressing: every key lives in the bucket array itself, and a
// collision is resolved by trying the next bucket (linear probing).
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers.
class LinearProbingHashSet {
 public:
  LinearProbingHashSet(Tracer& t, int buckets)
      : t_(&t), table_(t.buckets("table", buckets)), tombstone_(static_cast<std::size_t>(buckets), false) {}

  // The hash function: the bucket a key is tried in first, its home.
  int bucket_of(int key) const { return key % table_.count(); }

  bool contains(int key) {
    Search result = search(key);
    return result.found != -1;
  }

  // Add a key. Returns false if it was already there.
  bool add(int key) {
    Search result = search(key);
    if (result.found != -1) {
      return false;
    }
    if (tombstone_[result.free]) {
      tombstone_[result.free] = false;
      table_.mark(result.free, "idle");  // reuse the tombstone
    } else {
      used_++;
    }
    table_.put(result.free, key);
    count_++;
    if (used_ > kMaxLoad * table_.count()) {
      grow();
    }
    return true;
  }

  // Remove a key, leaving a tombstone. Returns false if it was not there.
  bool remove(int key) {
    Search result = search(key);
    if (result.found == -1) {
      return false;
    }
    table_.remove(result.found, 0);
    table_.mark(result.found, "rejected");
    tombstone_[result.found] = true;
    count_--;
    return true;
  }

  // Every key, bucket by bucket, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> keys;
    for (int bucket = 0; bucket < table_.count(); bucket++) {
      if (table_.size(bucket) == 1) {
        keys.push_back(table_.peek_key(bucket, 0));
      }
    }
    return keys;
  }

  int count() const { return count_; }  // keys
  int used() const { return used_; }    // keys and tombstones
  bool is_tombstone(int bucket) const { return tombstone_[bucket]; }

 private:
  static constexpr double kMaxLoad = 0.5;  // grow when more than half the buckets hold a key or a tombstone

  // The bucket holding the key (or -1), and the bucket a new key should go in.
  struct Search {
    int found;
    int free;
  };

  // Probe bucket after bucket from the key's home. A new key goes in the first tombstone
  // passed, otherwise in the empty bucket that ended the search.
  Search search(int key) {
    int bucket = bucket_of(key);
    t_->set("hash", std::to_string(key) + " mod " + std::to_string(table_.count()) + " = " + std::to_string(bucket));
    int free = -1;
    while (true) {
      table_.probe(bucket);
      if (table_.size(bucket) == 1) {
        if (table_.key(bucket, 0) == key) {
          return {bucket, free};
        }
      } else if (tombstone_[bucket]) {
        t_->note("A tombstone: a key was removed here, so the search goes on");
        if (free == -1) {
          free = bucket;
        }
      } else {
        return {-1, free != -1 ? free : bucket};  // an empty bucket ends the search
      }
      bucket = (bucket + 1) % table_.count();
    }
  }

  // Double the number of buckets and put every key back. Tombstones are not kept.
  void grow() {
    std::vector<int> keys = to_vector();
    t_->note("More than half used: double the buckets and rehash every key");
    table_.resize(2 * table_.count());
    tombstone_.assign(static_cast<std::size_t>(table_.count()), false);
    used_ = static_cast<int>(keys.size());
    for (int key : keys) {
      int bucket = bucket_of(key);
      while (table_.size(bucket) == 1) {
        bucket = (bucket + 1) % table_.count();
      }
      table_.put(bucket, key);
    }
  }

  Tracer* t_;
  TracedBuckets table_;
  std::vector<bool> tombstone_;  // buckets a key was removed from
  int count_ = 0;
  int used_ = 0;
};

void run(const Json& input, Tracer& t) {
  LinearProbingHashSet keys(t, static_cast<int>(input["buckets"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "add") {
      keys.add(key);
    } else if (name == "contains") {
      keys.contains(key);
    } else if (name == "remove") {
      keys.remove(key);
    }
  }
}

ALGOVIZ_TOPIC("hashing/hash-table-open-addressing", run)

}  // namespace
