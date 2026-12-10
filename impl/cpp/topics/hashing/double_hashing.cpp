// Double hashing: open addressing in which a second hash function chooses each key's step,
// so keys that collide in their first bucket go on to different buckets.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers in a table whose number of buckets is prime.
//
// Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
// h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
// m, so the sequence visits every bucket before it repeats.
class DoubleHashingSet {
 public:
  DoubleHashingSet(Tracer& t, int buckets)
      : t_(&t), table_(t.buckets("table", buckets)), tombstone_(static_cast<std::size_t>(buckets), false) {}

  // The first hash: the bucket a key is tried in first.
  int home(int key) const { return key % table_.count(); }

  // The second hash: how far apart the buckets a key tries are. From 1 to m - 1.
  int step(int key) const { return 1 + key % (table_.count() - 1); }

  bool contains(int key) {
    Search result = search(key);
    return result.found != -1;
  }

  // Add a key. Returns false if it was already there or the table is full.
  bool add(int key) {
    Search result = search(key);
    if (result.found != -1) {
      return false;
    }
    if (result.free == -1) {
      t_->note("No bucket is free: " + std::to_string(key) + " cannot be added");
      return false;
    }
    if (tombstone_[static_cast<std::size_t>(result.free)]) {
      tombstone_[static_cast<std::size_t>(result.free)] = false;
      table_.mark(result.free, "idle");  // reuse the tombstone
    }
    table_.put(result.free, key);
    count_++;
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
    tombstone_[static_cast<std::size_t>(result.found)] = true;
    count_--;
    return true;
  }

 private:
  // The bucket holding the key (or -1), and the bucket a new key should go in (or -1).
  struct Search {
    int found;
    int free;
  };

  // Probe the key's sequence of buckets. A new key goes in the first tombstone passed,
  // otherwise in the empty bucket that ended the search; if there is neither, nowhere.
  Search search(int key) {
    int m = table_.count();
    int first = home(key);
    int jump = step(key);
    t_->set("h1", std::to_string(key) + " mod " + std::to_string(m) + " = " + std::to_string(first));
    t_->set("h2", "1 + " + std::to_string(key) + " mod " + std::to_string(m - 1) + " = " + std::to_string(jump));
    int bucket = first;
    int free = -1;
    std::string sequence;
    for (int i = 0; i < m; i++) {
      table_.probe(bucket);
      sequence += (i > 0 ? ", " : "") + std::to_string(bucket);
      t_->set("probe", "(" + std::to_string(first) + " + " + std::to_string(i) + " × " + std::to_string(jump) +
                           ") mod " + std::to_string(m) + " = " + std::to_string(bucket));
      t_->set("sequence", sequence);
      if (table_.size(bucket) == 1) {
        if (table_.key(bucket, 0) == key) {
          return {bucket, free};
        }
      } else if (tombstone_[static_cast<std::size_t>(bucket)]) {
        t_->note("A tombstone: a key was removed here, so the search goes on");
        if (free == -1) {
          free = bucket;
        }
      } else {
        return {-1, free != -1 ? free : bucket};  // an empty bucket ends the search
      }
      bucket = (bucket + jump) % m;
    }
    t_->note("All " + std::to_string(m) + " buckets probed: there is no empty bucket to stop at");
    return {-1, free};
  }

  Tracer* t_;
  TracedBuckets table_;
  std::vector<bool> tombstone_;  // buckets a key was removed from
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  DoubleHashingSet keys(t, static_cast<int>(input["buckets"].as_int()));
  t.legend("rejected", "Tombstone");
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

ALGOVIZ_TOPIC("hashing/double-hashing", run)

}  // namespace
