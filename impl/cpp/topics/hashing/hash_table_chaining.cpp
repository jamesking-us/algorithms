// A hash table with separate chaining: each bucket holds a list of the keys that hash to it.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers.
class ChainedHashSet {
 public:
  ChainedHashSet(Tracer& t, int buckets) : t_(&t), table_(t.buckets("table", buckets)) {}

  // The hash function: which bucket a key belongs in.
  int bucket_of(int key) const { return key % table_.count(); }

  bool contains(int key) {
    int bucket = find_bucket(key);
    return position(bucket, key) != -1;
  }

  // Add a key. Returns false if it was already there.
  bool add(int key) {
    int bucket = find_bucket(key);
    if (position(bucket, key) != -1) {
      return false;
    }
    table_.put(bucket, key);
    count_++;
    if (count_ > kMaxLoad * table_.count()) {
      grow();
    }
    return true;
  }

  // Remove a key. Returns false if it was not there.
  bool remove(int key) {
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    if (i == -1) {
      return false;
    }
    table_.remove(bucket, i);
    count_--;
    return true;
  }

  // Every key, bucket by bucket, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> keys;
    for (int bucket = 0; bucket < table_.count(); bucket++) {
      for (int i = 0; i < table_.size(bucket); i++) {
        keys.push_back(table_.peek_key(bucket, i));
      }
    }
    return keys;
  }

 private:
  static constexpr double kMaxLoad = 1.0;  // grow when there are more keys than buckets

  // Where the key is in the bucket's chain, or -1. Compares one entry at a time.
  int position(int bucket, int key) {
    for (int i = 0; i < table_.size(bucket); i++) {
      if (table_.key(bucket, i) == key) {
        return i;
      }
    }
    return -1;
  }

  // Hash the key and go to its bucket.
  int find_bucket(int key) {
    int bucket = bucket_of(key);
    t_->set("hash", std::to_string(key) + " mod " + std::to_string(table_.count()) + " = " + std::to_string(bucket));
    table_.probe(bucket);
    return bucket;
  }

  // Double the number of buckets and put every key in its new bucket.
  void grow() {
    std::vector<int> keys = to_vector();
    t_->note("Too full: double the buckets and rehash every key");
    table_.resize(2 * table_.count());
    for (int key : keys) {
      table_.put(bucket_of(key), key);
    }
  }

  Tracer* t_;
  TracedBuckets table_;
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  ChainedHashSet keys(t, static_cast<int>(input["buckets"].as_int()));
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

ALGOVIZ_TOPIC("hashing/hash-table-chaining", run)

}  // namespace
