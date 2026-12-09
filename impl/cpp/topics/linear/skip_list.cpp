// A skip list: a sorted linked list with express lanes, built by tossing coins.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
const char* const kLinks[] = {"next", "L1", "L2", "L3"};

// Sorted keys in a linked list where some nodes also link far ahead.
//
// Every node is on level 0. Each node is also on level 1 with probability one half, on
// level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
class SkipList {
 public:
  SkipList(Tracer& t, int max_height, Prng& prng)
      : t_(t), max_height_(max_height), prng_(prng), nodes_(t.nodes("list", "list")) {
    // A node before every key, tall enough to start every lane.
    head_ = nodes_.create(0, "start");
    nodes_.pointer("head", head_);
  }

  bool contains(int key) {
    std::vector<TracedNode*> before = predecessors(key);
    TracedNode* ahead = before[0]->next();
    nodes_.drop("cur");
    return ahead != nullptr && ahead->peek() == key;
  }

  // Add a key at a height chosen by coin tosses. Returns false if it was already there.
  bool insert(int key) {
    std::vector<TracedNode*> before = predecessors(key);
    TracedNode* ahead = before[0]->next();
    if (ahead != nullptr && ahead->peek() == key) {
      nodes_.drop("cur");
      return false;
    }
    int height = toss_height();
    t_.set("height", height);
    if (height > height_) {
      height_ = height;  // the lanes above start at the head, which `before` already holds
    }
    TracedNode* node = nodes_.create(key);
    for (int level = 0; level < height; level++) {
      TracedNode* previous = before[static_cast<std::size_t>(level)];
      TracedNode* after = previous->child(kLinks[level]);
      if (after != nullptr) {
        node->set_child(kLinks[level], after);
      }
      previous->set_child(kLinks[level], node);
    }
    nodes_.drop("cur");
    return true;
  }

  // Unlink a key from every lane it is on. Returns false if it was not there.
  bool remove(int key) {
    std::vector<TracedNode*> before = predecessors(key);
    TracedNode* target = before[0]->next();
    if (target == nullptr || target->peek() != key) {
      nodes_.drop("cur");
      return false;
    }
    for (int level = 0; level < height_; level++) {
      TracedNode* previous = before[static_cast<std::size_t>(level)];
      if (previous->child(kLinks[level]) != target) {
        break;
      }
      previous->set_child(kLinks[level], target->child(kLinks[level]));
    }
    nodes_.free(target);
    while (height_ > 1 && head_->child(kLinks[height_ - 1]) == nullptr) {
      height_--;
    }
    nodes_.drop("cur");
    return true;
  }

  // The keys in increasing order, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> keys;
    for (const TracedNode* node = head_->next(); node != nullptr; node = node->next()) {
      keys.push_back(node->peek());
    }
    return keys;
  }

 private:
  // At each level, the last node whose key is less than `key`. Found from the top lane down.
  std::vector<TracedNode*> predecessors(int key) {
    std::vector<TracedNode*> before(static_cast<std::size_t>(max_height_), head_);
    TracedNode* cur = head_;
    nodes_.pointer("cur", cur);
    for (int level = height_ - 1; level >= 0; level--) {
      t_.set("level", level);
      TracedNode* ahead = cur->child(kLinks[level]);
      while (ahead != nullptr && ahead->value() < key) {
        cur = ahead;
        nodes_.pointer("cur", cur);
        ahead = cur->child(kLinks[level]);
      }
      before[static_cast<std::size_t>(level)] = cur;
    }
    return before;
  }

  // One level, and one more for each head tossed in a row, up to the limit.
  int toss_height() {
    int height = 1;
    while (height < max_height_ && prng_.next_int(2) == 1) {
      height++;
    }
    return height;
  }

  Tracer& t_;
  int max_height_;
  Prng& prng_;
  TracedNodes nodes_;
  TracedNode* head_ = nullptr;
  int height_ = 1;  // the number of levels in use
};

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  SkipList items(t, static_cast<int>(input["max_height"].as_int()), prng);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "insert") {
      items.insert(key);
    } else if (name == "contains") {
      items.contains(key);
    } else if (name == "remove") {
      items.remove(key);
    }
  }
}

ALGOVIZ_TOPIC("linear/skip-list", run)

}  // namespace
