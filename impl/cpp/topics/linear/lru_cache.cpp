// An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
// in order of use, so the least recently used one can be evicted when the cache is full.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// At most `capacity` keys with their values. Keys and values are integers.
//
// A table entry holds a key, its value and the key's node in the list. The traced table
// shows the first two; the nodes are kept beside it in `node_at_`.
class LruCache {
 public:
  LruCache(Tracer& t, int capacity, int buckets)
      : t_(&t),
        capacity_(capacity),
        table_(t.buckets("table", buckets)),
        node_at_(static_cast<std::size_t>(buckets)),
        nodes_(t.nodes("list", "list")) {}

  // The value cached for a key, or nothing. A hit makes the key the most recently used.
  std::optional<int> get(int key) {
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    if (i == -1) {
      t_->note("Miss: " + std::to_string(key) + " is not in the cache");
      return std::nullopt;
    }
    move_to_front(node_at_[bucket][i]);
    return table_.value(bucket, i);
  }

  // Cache a value for a key, making the key the most recently used.
  void put(int key, int value) {
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    if (i != -1) {
      table_.set_value(bucket, i, value);
      move_to_front(node_at_[bucket][i]);
      return;
    }
    table_.put(bucket, key, value);
    TracedNode* node = nodes_.create(key);
    node_at_[bucket].push_back(node);
    push_front(node);
    size_++;
    if (size_ > capacity_) {
      evict();
    }
  }

  // The keys from most to least recently used, untraced.
  std::vector<int> keys() const {
    std::vector<int> keys;
    for (TracedNode* node = head_; node != nullptr; node = node->next()) {
      keys.push_back(node->peek());
    }
    return keys;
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

  int size() const { return size_; }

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

  // Link a new node in before the head.
  void push_front(TracedNode* node) {
    if (head_ == nullptr) {
      tail_ = node;
      nodes_.pointer("tail", tail_);
    } else {
      node->set_next(head_);
      head_->set_prev(node);
    }
    head_ = node;
    nodes_.pointer("head", head_);
  }

  // Unlink a node from where it is and link it in before the head. Nothing is searched for.
  void move_to_front(TracedNode* node) {
    if (node == head_) {
      return;
    }
    TracedNode* before = node->prev();
    TracedNode* after = node->next();
    before->set_next(after);
    if (after == nullptr) {
      tail_ = before;
      nodes_.pointer("tail", tail_);
    } else {
      after->set_prev(before);
    }
    node->set_prev(nullptr);
    node->set_next(head_);
    head_->set_prev(node);
    head_ = node;
    nodes_.pointer("head", head_);
  }

  // Drop the least recently used key: the one in the tail node.
  void evict() {
    t_->note("One key too many: evict the least recently used, at the tail");
    TracedNode* node = tail_;
    int key = node->value();
    int bucket = find_bucket(key);
    int i = position(bucket, key);
    table_.remove(bucket, i);
    node_at_[bucket].erase(node_at_[bucket].begin() + i);
    tail_ = node->prev();
    nodes_.pointer("tail", tail_);
    if (tail_ == nullptr) {
      head_ = nullptr;
      nodes_.pointer("head", head_);
    } else {
      tail_->set_next(nullptr);
    }
    nodes_.free(node);
    size_--;
  }

  Tracer* t_;
  int capacity_;
  TracedBuckets table_;
  std::vector<std::vector<TracedNode*>> node_at_;  // node_at_[bucket][i] goes with entry i
  TracedNodes nodes_;
  TracedNode* head_ = nullptr;  // the most recently used key
  TracedNode* tail_ = nullptr;  // the least recently used key
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  LruCache cache(t, static_cast<int>(input["capacity"].as_int()), static_cast<int>(input["buckets"].as_int()));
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

ALGOVIZ_TOPIC("linear/lru-cache", run)

}  // namespace
