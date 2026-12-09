// Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
// so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of non-negative integers in two tables of the same size, one key to a bucket.
class CuckooHashSet {
 public:
  static constexpr int kMaxMoves = 6;  // placements one insert may make before the tables are rebuilt

  CuckooHashSet(Tracer& t, int buckets) : t_(&t) {
    tables_.push_back(t.buckets("first table", buckets));
    tables_.push_back(t.buckets("second table", buckets));
  }

  // The number of buckets in each table.
  int buckets() const { return tables_[0].count(); }

  // The two hash functions: a key's home in the first table (0) and in the second (1).
  int home(int which, int key) const {
    if (which == 0) {
      return key % buckets();
    }
    return (key / buckets()) % buckets();
  }

  bool contains(int key) { return find(key) != -1; }

  // Add a key. Returns false if it was already there.
  bool add(int key) {
    if (find(key) != -1) {
      return false;
    }
    int homeless = place(key);
    if (homeless != -1) {
      rebuild(homeless);
    }
    count_++;
    return true;
  }

  // Remove a key. Returns false if it was not there.
  bool remove(int key) {
    int which = find(key);
    if (which == -1) {
      return false;
    }
    tables_[which].remove(home(which, key), 0);
    count_--;
    return true;
  }

  // Every key: the first table bucket by bucket, then the second. Untraced.
  std::vector<int> to_vector() const {
    std::vector<int> keys;
    for (const TracedBuckets& table : tables_) {
      for (int bucket = 0; bucket < table.count(); bucket++) {
        if (table.size(bucket) == 1) {
          keys.push_back(table.peek_key(bucket, 0));
        }
      }
    }
    return keys;
  }

  int count() const { return count_; }

 private:
  // Put both hash values of a key in the variables panel.
  void show_homes(int key) {
    std::string n = std::to_string(buckets());
    t_->set("h1", std::to_string(key) + " mod " + n + " = " + std::to_string(home(0, key)));
    t_->set("h2", "(" + std::to_string(key) + " div " + n + ") mod " + n + " = " + std::to_string(home(1, key)));
  }

  // Which table holds the key, or -1. Reads the key's two homes and nothing else.
  int find(int key) {
    show_homes(key);
    for (int which = 0; which < 2; which++) {
      int bucket = home(which, key);
      tables_[which].probe(bucket);
      if (tables_[which].size(bucket) == 1 && tables_[which].key(bucket, 0) == key) {
        return which;
      }
    }
    return -1;
  }

  // Put a key in its home in the first table, pushing out whatever is there.
  //
  // The key pushed out goes to its home in the other table, and so on. Returns -1 once a
  // key lands in an empty bucket, or the key left without a bucket after kMaxMoves placements.
  int place(int key) {
    int carried = key;
    int which = 0;
    for (int move = 0; move < kMaxMoves; move++) {
      TracedBuckets& table = tables_[which];
      int bucket = home(which, carried);
      table.probe(bucket);
      if (table.size(bucket) == 0) {
        table.put(bucket, carried);
        return -1;
      }
      int evicted = table.key(bucket, 0);
      table.remove(bucket, 0);
      table.put(bucket, carried);
      carried = evicted;
      which = 1 - which;
      std::string name = which == 0 ? "first" : "second";
      t_->note(std::to_string(carried) + " is pushed out and goes to its home in the " + name + " table");
      show_homes(carried);
    }
    return carried;
  }

  // Double both tables and place every key again, until every key has a bucket.
  void rebuild(int homeless) {
    std::vector<int> keys = to_vector();
    keys.push_back(homeless);
    while (true) {
      t_->note(std::to_string(kMaxMoves) + " placements and " + std::to_string(homeless) +
               " still has no bucket: grow both tables to " + std::to_string(2 * buckets()) +
               " buckets and place every key again");
      int size = 2 * buckets();
      tables_[0].resize(size);
      tables_[1].resize(size);
      homeless = -1;
      for (int key : keys) {
        show_homes(key);
        homeless = place(key);
        if (homeless != -1) {
          break;
        }
      }
      if (homeless == -1) {
        return;
      }
    }
  }

  Tracer* t_;
  std::vector<TracedBuckets> tables_;
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  CuckooHashSet keys(t, static_cast<int>(input["buckets"].as_int()));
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

ALGOVIZ_TOPIC("hashing/cuckoo-hashing", run)

}  // namespace
