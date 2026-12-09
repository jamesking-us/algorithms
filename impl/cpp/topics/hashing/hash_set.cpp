// What a hash set is for: asking "have I seen this value before?" without searching a list.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers: a hash table with separate chaining.
class IntHashSet {
 public:
  IntHashSet(Tracer& t, int buckets) : t_(&t), table_(t.buckets("set", buckets)) {}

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

  int count() const { return count_; }

 private:
  // Hash the key and go to its bucket.
  int find_bucket(int key) {
    int bucket = key % table_.count();
    t_->set("hash", std::to_string(key) + " mod " + std::to_string(table_.count()) + " = " + std::to_string(bucket));
    table_.probe(bucket);
    return bucket;
  }

  // Where the key is in the bucket's chain, or -1.
  int position(int bucket, int key) {
    for (int i = 0; i < table_.size(bucket); i++) {
      if (table_.key(bucket, i) == key) {
        return i;
      }
    }
    return -1;
  }

  Tracer* t_;
  TracedBuckets table_;
  int count_ = 0;
};

// Copy the values of `a` to `result`, keeping only the first occurrence of each.
void unique(TracedArray& a, IntHashSet& seen, TracedList& result) {
  for (int i = 0; i < a.size(); i++) {
    a.pointer("i", i);
    int value = a.get(i);
    if (seen.add(value)) {
      result.append(value);
      a.mark(i, "path");
    } else {
      a.mark(i, "rejected");  // seen before
    }
  }
  a.pointer("i", -1);
}

// Put the values found in both `a` and `b` in `result`, each one once, in the order of `b`.
void intersection(TracedArray& a, TracedArray& b, IntHashSet& seen, TracedList& result) {
  for (int i = 0; i < a.size(); i++) {
    a.pointer("i", i);
    int value = a.get(i);
    seen.add(value);
  }
  a.pointer("i", -1);
  for (int j = 0; j < b.size(); j++) {
    b.pointer("j", j);
    int value = b.get(j);
    if (seen.remove(value)) {  // taken out, so a repeat in b is not reported again
      result.append(value);
      b.mark(j, "path");
    } else {
      b.mark(j, "rejected");
    }
  }
  b.pointer("j", -1);
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["a"]);
  const std::string& task = input["task"].as_string();
  if (task == "unique") {
    IntHashSet seen(t, static_cast<int>(input["buckets"].as_int()));
    TracedList result = t.list("result");
    unique(a, seen, result);
  } else if (task == "intersection") {
    TracedArray b = t.array("b", input["b"]);
    IntHashSet seen(t, static_cast<int>(input["buckets"].as_int()));
    TracedList result = t.list("result");
    intersection(a, b, seen, result);
  }
}

ALGOVIZ_TOPIC("hashing/hash-set", run)

}  // namespace
