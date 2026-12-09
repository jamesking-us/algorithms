// Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
// An insert finds a free bucket further on and hops it back, key by key, into that range.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers, one key to a bucket, each within `reach` buckets of its home.
//
// Each bucket also shows its key's distance from home, which is always less than `reach`.
class HopscotchHashSet {
 public:
  HopscotchHashSet(Tracer& t, int buckets, int reach) : t_(&t), reach_(reach), table_(t.buckets("table", buckets)) {}

  // The hash function: the first bucket of the key's neighbourhood.
  int home(int key) const { return key % table_.count(); }

  // The bucket holding the key, or -1. Looks in the key's neighbourhood and nowhere else.
  int find(int key) {
    int start = show_home(key);
    for (int distance = 0; distance < reach_; distance++) {
      int bucket = (start + distance) % table_.count();
      table_.probe(bucket);
      if (table_.size(bucket) == 1 && table_.key(bucket, 0) == key) {
        return bucket;
      }
    }
    return -1;
  }

  bool contains(int key) { return find(key) != -1; }

  // Add a key. Returns false if it was already there or no free bucket can be brought near.
  bool add(int key) {
    if (find(key) != -1) {
      return false;
    }
    int n = table_.count();
    if (count_ == n) {
      t_->note("The table is full");
      return false;
    }
    int start = home(key);
    // Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
    int distance = 0;
    int free = start;
    table_.probe(free);
    while (table_.size(free) == 1) {
      distance++;
      free = (start + distance) % n;
      table_.probe(free);
    }
    while (distance >= reach_) {
      t_->note("Bucket " + std::to_string(free) + " is free but " + std::to_string(distance) + " from home: bring it nearer");
      int hop = hop_back(free);
      if (hop == 0) {
        t_->note("No key before bucket " + std::to_string(free) + " may move into it: the table would have to grow");
        return false;
      }
      free = (free - hop + n) % n;
      distance -= hop;
    }
    table_.put(free, key, distance);
    count_++;
    return true;
  }

  // Remove a key. Nothing else moves, and no tombstone is needed.
  bool remove(int key) {
    int bucket = find(key);
    if (bucket == -1) {
      return false;
    }
    table_.remove(bucket, 0);
    count_--;
    return true;
  }

 private:
  int show_home(int key) {
    int n = table_.count();
    int start = home(key);
    int last = (start + reach_ - 1) % n;
    t_->set("hash", std::to_string(key) + " mod " + std::to_string(n) + " = " + std::to_string(start) + ": neighbourhood " +
                        std::to_string(start) + " to " + std::to_string(last));
    return start;
  }

  // Move a key from one of the H - 1 buckets before `free` into it, the furthest that may go.
  //
  // A key may move only if it stays within reach of its own home. Returns how far back the
  // free bucket went, or 0 if no key could move.
  int hop_back(int free) {
    int n = table_.count();
    for (int back = reach_ - 1; back > 0; back--) {
      int bucket = (free - back + n) % n;
      table_.probe(bucket);
      int resident = table_.key(bucket, 0);
      int moved = table_.value(bucket, 0) + back;  // its distance from home after the move
      if (moved < reach_) {
        t_->note("Key " + std::to_string(resident) + " moves from bucket " + std::to_string(bucket) + " to " +
                 std::to_string(free) + ", " + std::to_string(moved) + " from its home");
        table_.remove(bucket, 0);
        table_.put(free, resident, moved);
        return back;
      }
    }
    return 0;
  }

  Tracer* t_;
  int reach_;  // H, the size of a neighbourhood
  TracedBuckets table_;
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  HopscotchHashSet keys(t, static_cast<int>(input["buckets"].as_int()), static_cast<int>(input["reach"].as_int()));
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

ALGOVIZ_TOPIC("hashing/hopscotch-hashing", run)

}  // namespace
