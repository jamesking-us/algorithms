// An LFU cache: when it is full, it evicts the key that has been used least often, and among
// those the one that has gone longest without being used. Every operation takes constant time.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// At most `capacity` keys with their values, for a capacity of at least 1. Keys and values are integers.
//
// A table entry holds a key, its value, how often the key has been used, and the key's node.
// The traced table shows the first two; the others are kept beside it in `uses_at_` and `node_at_`.
//
// For every number of uses there is a doubly linked list of the keys used that often, from
// the least to the most recently used. Each list starts with a header node that holds no
// key, so that linking and unlinking never meet an empty list: `newer` links lead from the
// header down the list and `parent` links lead back.
class LfuCache {
 public:
  LfuCache(Tracer& t, int capacity, int buckets)
      : t_(&t),
        capacity_(capacity),
        table_(t.buckets("table", buckets)),
        uses_at_(static_cast<std::size_t>(buckets)),
        node_at_(static_cast<std::size_t>(buckets)),
        nodes_(t.nodes("lists", "tree")) {
    add_list();
  }

  // The value cached for a key, or nothing. A hit counts as one more use of the key.
  std::optional<int> get(int key) {
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    if (i == -1) {
      t_->note("Miss: " + std::to_string(key) + " is not in the cache");
      return std::nullopt;
    }
    use(bucket, i);
    return table_.value(bucket, i);
  }

  // Cache a value for a key. Changing the value of a cached key counts as a use of it.
  void put(int key, int value) {
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    if (i != -1) {
      table_.set_value(bucket, i, value);
      use(bucket, i);
      return;
    }
    if (size_ == capacity_) {
      evict();  // before the new key goes in: with its single use, it would be the victim itself
    }
    table_.put(bucket, key, value);
    TracedNode* node = nodes_.create(key);
    uses_at_[bucket].push_back(1);
    node_at_[bucket].push_back(node);
    append(node, 1);
    set_least(1);
    size_++;
  }

  // For each number of uses from 1 up, its keys from least to most recently used. Untraced.
  std::vector<std::vector<int>> keys_by_use() const {
    std::vector<std::vector<int>> lists;
    for (TracedNode* header : headers_) {
      std::vector<int> keys;
      for (TracedNode* node = header->child("newer"); node != nullptr; node = node->child("newer")) {
        keys.push_back(node->peek());
      }
      lists.push_back(keys);
    }
    return lists;
  }

  // Every (key, value) pair in the table, bucket by bucket, untraced.
  std::vector<std::pair<int, int>> items() const {
    std::vector<std::pair<int, int>> items;
    for (int bucket = 0; bucket < table_.count(); bucket++) {
      for (int i = 0; i < table_.size(bucket); i++) {
        items.emplace_back(table_.peek_key(bucket, i), table_.value(bucket, i));
      }
    }
    return items;
  }

 private:
  // Start the list for one more use than the longest-used key has had so far.
  void add_list() {
    int uses = static_cast<int>(headers_.size()) + 1;
    TracedNode* header = nodes_.create(uses, "×" + std::to_string(uses));
    headers_.push_back(header);
    last_.push_back(header);
  }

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

  // Count one more use of an entry: move its node to the end of the next list.
  void use(int bucket, int i) {
    TracedNode* node = node_at_[bucket][i];
    int uses = uses_at_[bucket][i];
    TracedNode* before = node->parent();
    TracedNode* after = node->child("newer");
    if (uses == static_cast<int>(headers_.size())) {
      add_list();
    }
    append(node, uses + 1);  // join the next list first, then close the gap in the old one
    close_gap(before, after, uses);
    if (after != nullptr) {
      node->set_child("newer", nullptr);
    }
    uses_at_[bucket][i] = uses + 1;
    if (uses == least_ && last_[uses - 1] == headers_[uses - 1]) {
      set_least(uses + 1);  // that was the last of the least used keys
    }
  }

  // Remember the smallest number of uses of any key.
  void set_least(int uses) {
    if (uses != least_) {
      least_ = uses;
      t_->set("least uses", uses);
    }
  }

  // Link a node in at the end of the list for `uses`: it is the most recently used key there.
  void append(TracedNode* node, int uses) {
    TracedNode* last = last_[uses - 1];
    last->set_child("newer", node);
    node->set_parent(last);
    last_[uses - 1] = node;
  }

  // Join the two neighbours of a node that leaves the list for `uses`. Nothing is searched for.
  void close_gap(TracedNode* before, TracedNode* after, int uses) {
    before->set_child("newer", after);
    if (after == nullptr) {
      last_[uses - 1] = before;
    } else {
      after->set_parent(before);
    }
  }

  // Drop the first key of the list for the smallest number of uses.
  void evict() {
    t_->note("The cache is full: of the keys used least often, evict the least recently used");
    TracedNode* node = headers_[least_ - 1]->child("newer");
    node->mark("rejected");
    int key = node->value();
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    table_.remove(bucket, i);
    uses_at_[bucket].erase(uses_at_[bucket].begin() + i);
    node_at_[bucket].erase(node_at_[bucket].begin() + i);
    close_gap(headers_[least_ - 1], node->child("newer"), least_);
    nodes_.free(node);
    size_--;
  }

  Tracer* t_;
  int capacity_;
  TracedBuckets table_;
  // uses_at_[bucket][i] and node_at_[bucket][i] go with entry i of the bucket.
  std::vector<std::vector<int>> uses_at_;
  std::vector<std::vector<TracedNode*>> node_at_;
  TracedNodes nodes_;
  std::vector<TracedNode*> headers_;  // headers_[u - 1] starts the list of the keys used u times
  std::vector<TracedNode*> last_;     // last_[u - 1] ends that list: its header, while the list is empty
  int least_ = 0;                     // the smallest number of uses of any key in the cache
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  LfuCache cache(t, static_cast<int>(input["capacity"].as_int()), static_cast<int>(input["buckets"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "get") {
      cache.get(key);
    } else if (name == "put") {
      cache.put(key, static_cast<int>(operation[2].as_int()));
    }
  }
}

ALGOVIZ_TOPIC("linear/lfu-cache", run)

}  // namespace
