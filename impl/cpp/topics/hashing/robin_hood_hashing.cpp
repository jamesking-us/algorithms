// Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
// key that is closer to its own, so that no key ends up much further away than the rest.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers in a fixed number of buckets.
//
// Each bucket holds at most one key, and with it the key's distance from its home
// bucket: how many buckets past the one its hash names it had to go.
class RobinHoodHashSet {
 public:
  RobinHoodHashSet(Tracer& t, int buckets) : t_(&t), table_(t.buckets("table", buckets)) {}

  // The hash function: the bucket a key is tried in first.
  int home(int key) const { return key % table_.count(); }

  bool contains(int key) { return find(key) != -1; }

  // Add a key. Returns false if it was already there or the table is full.
  bool add(int key) {
    if (count_ == table_.count()) {
      t_->note("The table is full");
      return false;
    }
    int bucket = home(key);
    t_->set("hash", std::to_string(key) + " mod " + std::to_string(table_.count()) + " = " + std::to_string(bucket));
    int carried = key;
    int distance = 0;
    while (true) {
      table_.probe(bucket);
      if (table_.size(bucket) == 0) {
        table_.put(bucket, carried, distance);
        count_++;
        return true;
      }
      int resident = table_.key(bucket, 0);
      if (resident == carried) {
        return false;
      }
      int resident_distance = table_.value(bucket, 0);
      if (resident_distance < distance) {
        // Take from the rich and give to the poor: the key further from home gets the bucket.
        t_->note(std::to_string(resident) + " is " + std::to_string(resident_distance) + " from home and " +
                 std::to_string(carried) + " is " + std::to_string(distance) + ": " + std::to_string(carried) +
                 " takes the bucket and " + std::to_string(resident) + " moves on");
        table_.remove(bucket, 0);
        table_.put(bucket, carried, distance);
        carried = resident;
        distance = resident_distance;
      }
      bucket = (bucket + 1) % table_.count();
      distance++;
    }
  }

  // Remove a key and close the gap by moving the keys after it one bucket back.
  bool remove(int key) {
    int bucket = find(key);
    if (bucket == -1) {
      return false;
    }
    table_.remove(bucket, 0);
    count_--;
    int following = (bucket + 1) % table_.count();
    while (table_.size(following) == 1 && table_.value(following, 0) > 0) {
      int moved = table_.peek_key(following, 0);
      int distance = table_.value(following, 0);
      table_.remove(following, 0);
      table_.put(bucket, moved, distance - 1);
      bucket = following;
      following = (bucket + 1) % table_.count();
    }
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

 private:
  // The bucket holding the key, or -1. Stops as soon as the key could not be further on.
  int find(int key) {
    int bucket = home(key);
    t_->set("hash", std::to_string(key) + " mod " + std::to_string(table_.count()) + " = " + std::to_string(bucket));
    int distance = 0;
    while (distance < table_.count()) {
      table_.probe(bucket);
      if (table_.size(bucket) == 0) {
        return -1;
      }
      if (table_.key(bucket, 0) == key) {
        return bucket;
      }
      if (table_.value(bucket, 0) < distance) {
        t_->note(std::to_string(table_.peek_key(bucket, 0)) + " is nearer its home than " + std::to_string(key) +
                 " would be here, so " + std::to_string(key) + " cannot be further on");
        return -1;
      }
      bucket = (bucket + 1) % table_.count();
      distance++;
    }
    return -1;
  }

  Tracer* t_;
  TracedBuckets table_;
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  RobinHoodHashSet keys(t, static_cast<int>(input["buckets"].as_int()));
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

ALGOVIZ_TOPIC("hashing/robin-hood-hashing", run)

}  // namespace
