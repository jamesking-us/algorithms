// Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
// takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
// and splits off what it needs; a freed block is merged with free neighbours.
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class FreeListAllocator {
 public:
  FreeListAllocator(Tracer& t, int size, std::string fit)
      : t_(&t),
        fit_(std::move(fit)),
        // The first unit of every block is its header and holds the block's size.
        memory_(t.array("memory", header_row(size))),
        blocks_(t.nodes("free list", "list")) {
    head_ = new_free_block(0, size);
    blocks_.pointer("head", head_);
    show_free_space();
  }

  // Reserve `size` units for `name`. Return the address, or -1 if no free block is big enough.
  int malloc(const std::string& name, int size) {
    TracedNode* prev = nullptr;
    TracedNode* node = head_;
    TracedNode* chosen = nullptr;
    TracedNode* chosen_prev = nullptr;
    while (node != nullptr) {
      blocks_.pointer("cur", node);
      int block = node->value();
      if (block >= size) {
        if (fit_ == "first") {
          chosen = node;
          chosen_prev = prev;
          break;
        }
        if (chosen == nullptr || (fit_ == "best" && block < chosen->peek()) ||
            (fit_ == "worst" && block > chosen->peek())) {
          chosen = node;
          chosen_prev = prev;
          blocks_.pointer("choice", chosen);
        }
      }
      prev = node;
      node = node->next();
    }
    if (head_ != nullptr) blocks_.drop("cur");
    if (chosen != nullptr && fit_ != "first") blocks_.drop("choice");
    if (chosen == nullptr) {
      t_->note("No free block holds " + std::to_string(size) + " units, although " + std::to_string(total_free()) +
               " units are free: " + name + " fails");
      return -1;
    }

    int address = start_[chosen->id()];
    int left = chosen->peek() - size;
    if (left == 0) {
      // An exact fit: the whole block leaves the free list.
      if (chosen_prev == nullptr) {
        head_ = chosen->next();
        blocks_.pointer("head", head_);
      } else {
        chosen_prev->set_next(chosen->next());
      }
      blocks_.free(chosen);
    } else {
      // Split: the front is handed out and the rest stays free.
      chosen->set_value(left);
      start_[chosen->id()] = address + size;
      chosen->note("@" + std::to_string(address + size));
      memory_.set(address + size, left);
    }
    memory_.set(address, size);
    memory_.range(name, address, address + size - 1);
    allocated_[name] = {address, size};
    show_free_space();
    return address;
  }

  // Return `name`'s block to the free list, merging it with a free block on either side.
  // A name that holds no block (its malloc failed) is ignored.
  void free(const std::string& name) {
    auto found = allocated_.find(name);
    if (found == allocated_.end()) return;
    auto [address, size] = found->second;
    allocated_.erase(found);
    memory_.range(name, 1, 0);
    // Find its place in address order: after prev, before node.
    TracedNode* prev = nullptr;
    TracedNode* node = head_;
    while (node != nullptr && start_[node->id()] < address) {
      blocks_.pointer("cur", node);
      prev = node;
      node = node->next();
    }
    if (prev != nullptr) blocks_.drop("cur");
    TracedNode* block = new_free_block(address, size);
    block->set_next(node);
    if (prev == nullptr) {
      head_ = block;
      blocks_.pointer("head", head_);
    } else {
      prev->set_next(block);
    }

    if (node != nullptr && address + size == start_[node->id()]) {
      // The block after is free too: absorb it.
      int following = node->value();
      block->set_value(size + following);
      memory_.set(address, size + following);
      memory_.set(address + size, 0);  // its header is now ordinary space
      block->set_next(node->next());
      blocks_.free(node);
    }
    if (prev != nullptr && start_[prev->id()] + prev->peek() == address) {
      // The block before is free too: it absorbs this one.
      int preceding = prev->value();
      int merged = preceding + block->peek();
      prev->set_value(merged);
      memory_.set(start_[prev->id()], merged);
      memory_.set(address, 0);
      prev->set_next(block->next());
      blocks_.free(block);
    }
    show_free_space();
  }

  int total_free() const {
    int total = 0;
    for (TracedNode* node = head_; node != nullptr; node = node->next()) total += node->peek();
    return total;
  }

  int largest_free() const {
    int largest = 0;
    for (TracedNode* node = head_; node != nullptr; node = node->next()) largest = std::max(largest, node->peek());
    return largest;
  }

 private:
  static std::vector<int> header_row(int size) {
    std::vector<int> units(static_cast<std::size_t>(size), 0);
    units[0] = size;
    return units;
  }

  TracedNode* new_free_block(int address, int size) {
    TracedNode* node = blocks_.create(size);
    node->note("@" + std::to_string(address));
    start_[node->id()] = address;
    return node;
  }

  // Fragmentation at a glance: all the free space, and the most of it one request can get.
  void show_free_space() {
    t_->set("total free", total_free());
    t_->set("largest free block", largest_free());
  }

  Tracer* t_;
  std::string fit_;
  TracedArray memory_;
  TracedNodes blocks_;
  std::map<int, int> start_;  // node id -> address of the free block it stands for
  std::map<std::string, std::pair<int, int>> allocated_;  // name -> address, size
  TracedNode* head_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  FreeListAllocator allocator(t, static_cast<int>(input["size"].as_int()), input["fit"].as_string());
  for (const Json& request : input["requests"].as_array()) {
    const std::string& kind = request[0].as_string();
    if (kind == "malloc") {
      allocator.malloc(request[1].as_string(), static_cast<int>(request[2].as_int()));
    } else if (kind == "free") {
      allocator.free(request[1].as_string());
    }
  }
}

ALGOVIZ_TOPIC("systems/free-list-allocation", run)

}  // namespace
