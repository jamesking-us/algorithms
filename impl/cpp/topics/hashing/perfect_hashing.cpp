// Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
// places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
// b^2 slots and its own hash, drawn at random until no two of its keys collide.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kPrime = 101;  // keys must be smaller than this
const std::vector<std::string> kColumns = {"keys", "slots", "a", "b", "tries"};

// A member of the universal family: ((a * key + b) mod 101) mod size.
int universal(int a, int b, int key, int size) { return (a * key + b) % kPrime % size; }

std::vector<std::string> bucket_names(int n) {
  std::vector<std::string> names;
  for (int j = 0; j < n; j++) {
    names.push_back(std::to_string(j));
  }
  return names;
}

std::string formula(int a, int b, const std::string& x, int size) {
  return "((" + std::to_string(a) + "*" + x + " + " + std::to_string(b) + ") mod " + std::to_string(kPrime) + ") mod " +
         std::to_string(size);
}

// A set of distinct keys below 101, fixed when it is built.
class PerfectHashSet {
 public:
  PerfectHashSet(Tracer& t, const std::vector<int>& keys, std::uint64_t seed)
      : t_(&t),
        prng_(seed),
        first_(t.buckets("first level", static_cast<int>(keys.size()))),
        hash_(first_level(keys)),
        params_(t.table("second-level hashes", bucket_names(static_cast<int>(keys.size())), kColumns)),
        second_(t.buckets("second level", layout(), labels_)) {
    for (int j = 0; j < first_.count(); j++) {
      second_level(j);
    }
  }

  // Two reads: the key's row of parameters, then one slot of the second level.
  bool contains(int key) {
    int n = first_.count();
    int j = universal(hash_.first, hash_.second, key, n);
    t_->set("h", formula(hash_.first, hash_.second, std::to_string(key), n) + " = " + std::to_string(j));
    int size = sizes_[static_cast<std::size_t>(j)];
    if (size == 0) {
      params_.get(j, 1);
      t_->note("Bucket " + std::to_string(j) + " has no keys, so " + std::to_string(key) + " is not in the set");
      return false;
    }
    int a = params_.get(j, 2);
    int b = params_.get(j, 3);
    int slot = universal(a, b, key, size);
    t_->set("h", formula(a, b, std::to_string(key), size) + " = " + std::to_string(slot));
    int at = starts_[static_cast<std::size_t>(j)] + slot;
    second_.probe(at);
    if (second_.size(at) == 1 && second_.key(at, 0) == key) {
      return true;
    }
    t_->note(std::to_string(key) + " is not in the set: slot " + std::to_string(j) + "." + std::to_string(slot) +
             " is the only place it could be");
    return false;
  }

 private:
  // A random member of the universal family: 1 <= a < 101, 0 <= b < 101.
  std::pair<int, int> draw() {
    int a = 1 + prng_.next_int(kPrime - 1);
    int b = prng_.next_int(kPrime);
    return {a, b};
  }

  // Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n.
  std::pair<int, int> first_level(const std::vector<int>& keys) {
    int n = static_cast<int>(keys.size());
    while (true) {
      auto [a, b] = draw();
      t_->set("h", formula(a, b, "x", n));
      for (int key : keys) {
        first_.put(universal(a, b, key, n), key);
      }
      int space = 0;
      for (int j = 0; j < n; j++) {
        space += first_.size(j) * first_.size(j);
      }
      t_->set("second-level slots", "sum of squares = " + std::to_string(space) + ", at most " + std::to_string(4 * n));
      if (space <= 4 * n) {
        return {a, b};
      }
      t_->note("The buckets are too uneven: " + std::to_string(space) + " slots would be more than " + std::to_string(4 * n) +
               ". Draw another first hash");
      first_.resize(n);
    }
  }

  // Where each bucket's table begins in the second level, and its labels: "j.s" for slot s of bucket j.
  int layout() {
    for (int j = 0; j < first_.count(); j++) {
      int size = first_.size(j) * first_.size(j);
      starts_.push_back(static_cast<int>(labels_.size()));
      sizes_.push_back(size);
      for (int s = 0; s < size; s++) {
        labels_.push_back(std::to_string(j) + "." + std::to_string(s));
      }
    }
    return static_cast<int>(labels_.size());
  }

  // Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots.
  void second_level(int j) {
    int count = first_.size(j);
    int size = sizes_[static_cast<std::size_t>(j)];
    int start = starts_[static_cast<std::size_t>(j)];
    params_.set(j, 0, count);
    params_.set(j, 1, size);
    if (count == 0) {
      return;
    }
    int tries = 0;
    while (true) {
      tries++;
      auto [a, b] = draw();
      params_.set(j, 2, a);
      params_.set(j, 3, b);
      params_.set(j, 4, tries);
      t_->set("h", formula(a, b, "x", size));
      std::vector<int> placed;
      for (int i = 0; i < count; i++) {
        int key = first_.key(j, i);
        int slot = start + universal(a, b, key, size);
        second_.probe(slot);
        if (second_.size(slot) == 1) {
          t_->note(std::to_string(key) + " collides with " + std::to_string(second_.peek_key(slot, 0)) + " in slot " +
                   std::to_string(j) + "." + std::to_string(slot - start) + ": empty this table and draw again");
          for (int taken : placed) {
            second_.remove(taken, 0);
          }
          break;
        }
        second_.put(slot, key);
        placed.push_back(slot);
      }
      if (static_cast<int>(placed.size()) == count) {
        return;
      }
    }
  }

  Tracer* t_;
  Prng prng_;
  TracedBuckets first_;
  std::pair<int, int> hash_;  // a and b of the first-level hash
  TracedGrid params_;
  std::vector<int> starts_;  // where each bucket's table begins in the second level
  std::vector<int> sizes_;
  std::vector<std::string> labels_;
  TracedBuckets second_;
};

void run(const Json& input, Tracer& t) {
  std::vector<int> keys;
  for (const Json& key : input["keys"].as_array()) {
    keys.push_back(static_cast<int>(key.as_int()));
  }
  PerfectHashSet set(t, keys, static_cast<std::uint64_t>(input["seed"].as_int()));
  for (const Json& key : input["lookups"].as_array()) {
    set.contains(static_cast<int>(key.as_int()));
  }
}

ALGOVIZ_TOPIC("hashing/perfect-hashing", run)

}  // namespace
