// Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
// request is rounded up to a power of two, and a larger free block is split in halves, called
// buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
// the two merge back into the block they were split from.
#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class BuddyAllocator {
 public:
  BuddyAllocator(Tracer& t, int size)
      : t_(&t),
        top_(order_for(size)),
        // The first unit of every block, free or allocated, holds the block's size.
        memory_(t.array("memory", header_row(size))),
        tree_(t.nodes("blocks", "tree")),
        free_lists_(t.buckets("free lists", top_ + 1)) {  // list k holds the free blocks of 2^k units
    TracedNode* root = new_block(0, top_);
    tree_.pointer("root", root);
    free_lists_.put(top_, 0, "@0");
  }

  // Give `name` a block of at least `units` units. Return its address, or -1.
  int malloc(const std::string& name, int units) {
    int order = order_for(units);
    int k = order;
    while (k <= top_) {
      free_lists_.probe(k);
      if (free_lists_.size(k) > 0) break;
      k++;  // nothing free of this size: look at the next size up
    }
    if (k > top_) {
      t_->note("No free block has " + std::to_string(1 << order) + " or more units: " + name + " fails");
      return -1;
    }

    int address = free_lists_.key(k, 0);
    free_lists_.remove(k, 0);
    while (k > order) {
      // Split: keep the lower half and put its buddy, the upper half, on the free list.
      k--;
      int buddy = address + (1 << k);
      TracedNode* parent = blocks_.at({address, k + 1});
      parent->mark("visited");
      TracedNode* lower = new_block(address, k);
      parent->set_left(lower);
      TracedNode* upper = new_block(buddy, k);
      parent->set_right(upper);
      memory_.set(address, 1 << k);
      memory_.set(buddy, 1 << k);
      free_lists_.put(k, buddy, "@" + std::to_string(buddy));
    }
    blocks_.at({address, order})->mark("done");
    memory_.range(name, address, address + (1 << order) - 1);
    allocated_[name] = {address, order, units};
    wasted_ += (1 << order) - units;
    t_->set("wasted inside blocks", wasted_);
    return address;
  }

  // Return `name`'s block, merging it with its buddy for as long as the buddy is free.
  // A name that holds no block is ignored.
  void free(const std::string& name) {
    auto found_name = allocated_.find(name);
    if (found_name == allocated_.end()) return;
    auto [address, order, units] = found_name->second;
    allocated_.erase(found_name);
    wasted_ -= (1 << order) - units;
    t_->set("wasted inside blocks", wasted_);
    memory_.range(name, 1, 0);
    blocks_.at({address, order})->mark("idle");
    while (order < top_) {
      int buddy = address ^ (1 << order);  // the other half of the block this one was split from
      free_lists_.probe(order);
      int found = -1;
      for (int i = 0; i < free_lists_.size(order); i++) {
        if (free_lists_.key(order, i) == buddy) {
          found = i;
          break;
        }
      }
      if (found < 0) break;  // the buddy is in use, or split: no merge
      free_lists_.remove(order, found);
      int low = std::min(address, buddy);
      memory_.set(std::max(address, buddy), 0);  // the upper half's header becomes ordinary space
      memory_.set(low, 1 << (order + 1));
      tree_.free(take({low, order}));
      tree_.free(take({low + (1 << order), order}));
      blocks_.at({low, order + 1})->mark("idle");
      address = low;
      order++;
    }
    free_lists_.put(order, address, "@" + std::to_string(address));
  }

 private:
  // The smallest k with 2^k >= units.
  static int order_for(int units) {
    int order = 0;
    while ((1 << order) < units) order++;
    return order;
  }

  static std::vector<int> header_row(int size) {
    std::vector<int> units(static_cast<std::size_t>(size), 0);
    units[0] = size;
    return units;
  }

  TracedNode* new_block(int address, int order) {
    TracedNode* node = tree_.create(1 << order);
    node->note("@" + std::to_string(address));
    blocks_[{address, order}] = node;
    return node;
  }

  TracedNode* take(std::pair<int, int> key) {
    TracedNode* node = blocks_.at(key);
    blocks_.erase(key);
    return node;
  }

  Tracer* t_;
  int top_;  // the heap is one block of 2^top units
  TracedArray memory_;
  TracedNodes tree_;
  TracedBuckets free_lists_;
  std::map<std::pair<int, int>, TracedNode*> blocks_;  // (address, order) -> the block's node
  std::map<std::string, std::array<int, 3>> allocated_;  // name -> address, order, units asked for
  int wasted_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Allocated");
  t.legend("visited", "Split");
  BuddyAllocator allocator(t, static_cast<int>(input["size"].as_int()));
  for (const Json& request : input["requests"].as_array()) {
    const std::string& kind = request[0].as_string();
    if (kind == "malloc") {
      allocator.malloc(request[1].as_string(), static_cast<int>(request[2].as_int()));
    } else if (kind == "free") {
      allocator.free(request[1].as_string());
    }
  }
}

ALGOVIZ_TOPIC("systems/buddy-allocator", run)

}  // namespace
