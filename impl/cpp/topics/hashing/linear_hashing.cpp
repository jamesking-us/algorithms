// Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
// bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers in buckets of `capacity` keys, plus overflow chains.
//
// The table starts with `initial` buckets and may grow to `room`. In round `level` the
// hash is key mod (initial * 2^level); buckets before the split pointer have already been
// split this round, and their keys are placed by the next round's hash instead.
class LinearHashTable {
 public:
  LinearHashTable(Tracer& t, int initial, int capacity, int room)
      : t_(&t), initial_(initial), capacity_(capacity), table_(t.buckets("table", room)) {
    t.legend("pivot", "Next to split");
    table_.mark(0, "pivot");
    show();
  }

  // The number of buckets in use.
  int buckets() const { return (initial_ << level_) + split_; }

  // The key's bucket: by this round's hash, or the next round's if that bucket is already split.
  int address(int key) {
    int size = initial_ << level_;
    int bucket = key % size;
    if (bucket < split_) {
      bucket = key % (2 * size);
      t_->set("hash", std::to_string(key) + " mod " + std::to_string(size) + " = " + std::to_string(key % size) +
                          ", already split: " + std::to_string(key) + " mod " + std::to_string(2 * size) + " = " +
                          std::to_string(bucket));
    } else {
      t_->set("hash", std::to_string(key) + " mod " + std::to_string(size) + " = " + std::to_string(bucket));
    }
    return bucket;
  }

  bool contains(int key) { return find(address(key), key); }

  // Add a key. Returns false if it was already there. An overflow triggers one split.
  bool add(int key) {
    int bucket = address(key);
    if (find(bucket, key)) {
      return false;
    }
    bool overflow = table_.size(bucket) >= capacity_;
    table_.put(bucket, key);
    if (overflow) {
      t_->note("Bucket " + std::to_string(bucket) + " holds more than " + std::to_string(capacity_) + " keys: " +
               std::to_string(key) + " goes on its overflow chain");
      split_next();
    }
    return true;
  }

 private:
  void show() {
    t_->set("level", level_);
    t_->set("split pointer", split_);
    t_->set("buckets in use", buckets());
  }

  bool find(int bucket, int key) {
    table_.probe(bucket);
    for (int i = 0; i < table_.size(bucket); i++) {
      if (table_.key(bucket, i) == key) {
        return true;
      }
    }
    return false;
  }

  // Split the bucket at the split pointer into itself and one new bucket at the end.
  void split_next() {
    int size = initial_ << level_;
    if (size + split_ == table_.count()) {
      t_->note("There is no room for another bucket, so the table does not grow");
      return;
    }
    int old = split_;
    int fresh = old + size;
    t_->note("Split bucket " + std::to_string(old) + ", the one at the split pointer: its keys are rehashed mod " +
             std::to_string(2 * size) + ", into " + std::to_string(old) + " or " + std::to_string(fresh));
    table_.probe(old);
    int i = 0;
    while (i < table_.size(old)) {
      int key = table_.key(old, i);
      if (key % (2 * size) == fresh) {
        table_.remove(old, i);
        table_.put(fresh, key);
      } else {
        i++;
      }
    }
    table_.mark(old, "idle");
    split_++;
    if (split_ == size) {
      level_++;
      split_ = 0;
      t_->note("Every bucket of the round is split: the table has " + std::to_string(2 * size) +
               " buckets and the pointer goes back to 0");
    }
    table_.mark(split_, "pivot");
    show();
  }

  Tracer* t_;
  int initial_;
  int capacity_;
  int level_ = 0;
  int split_ = 0;  // the next bucket to split
  TracedBuckets table_;
};

void run(const Json& input, Tracer& t) {
  LinearHashTable table(t, static_cast<int>(input["buckets"].as_int()), static_cast<int>(input["capacity"].as_int()),
                        static_cast<int>(input["room"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "add") {
      table.add(key);
    } else if (name == "contains") {
      table.contains(key);
    }
  }
}

ALGOVIZ_TOPIC("hashing/linear-hashing", run)

}  // namespace
