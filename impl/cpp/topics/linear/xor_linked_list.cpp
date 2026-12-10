// An XOR linked list: a doubly linked list in which each node keeps one link, the address of
// the node before it xor the address of the node after it.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kValue = 0;  // the rows of the memory table
constexpr int kLink = 1;
constexpr int kNull = 0;  // the address of no node

// x written in `width` binary digits.
std::string binary(int x, int width) {
  std::string digits;
  for (int k = width - 1; k >= 0; k--) {
    digits += ((x >> k) & 1) == 1 ? "1" : "0";
  }
  return digits;
}

std::vector<std::string> address_labels(int capacity) {
  std::vector<std::string> labels;
  for (int a = 1; a <= capacity; a++) {
    labels.push_back(std::to_string(a));
  }
  return labels;
}

// The number of binary digits in x.
int bit_length(int x) {
  int length = 0;
  while (x > 0) {
    length++;
    x >>= 1;
  }
  return length;
}

// A list of integers stored in a small memory of numbered cells.
//
// The node at address a keeps its value in memory[value][a] and, in memory[link][a],
// prev xor next: the addresses of its two neighbours combined into one number. Address 0
// means no node, so the ends of the list keep the address of their only neighbour.
class XorLinkedList {
 public:
  XorLinkedList(Tracer& t, int capacity, std::vector<int> addresses)
      : t_(&t),
        capacity_(capacity),
        width_(bit_length(capacity) > 4 ? bit_length(capacity) : 4),
        memory_(t.table("memory", {"value", "link"}, address_labels(capacity))),
        free_(std::move(addresses)),
        used_(static_cast<std::size_t>(capacity + 1), false) {
    t.legend("active", "Current node");
    t.legend("visited", "Passed");
  }

  // Add a value before the head. Returns false if memory is full.
  bool push_front(int value) {
    if (free_.empty()) {
      t_->note("No free address: memory is full");
      return false;
    }
    int address = allocate();
    memory_.set(kValue, address - 1, value);
    memory_.set(kLink, address - 1, kNull ^ head_);  // no node before it, the old head after it
    if (head_ != kNull) {
      relink(head_, kNull, address);  // the old head's prev was 0 and is now the new node
    } else {
      tail_ = address;
    }
    head_ = address;
    count_++;
    show_ends();
    return true;
  }

  // Add a value after the tail. Returns false if memory is full.
  bool push_back(int value) {
    if (free_.empty()) {
      t_->note("No free address: memory is full");
      return false;
    }
    int address = allocate();
    memory_.set(kValue, address - 1, value);
    memory_.set(kLink, address - 1, tail_ ^ kNull);  // the old tail before it, no node after it
    if (tail_ != kNull) {
      relink(tail_, kNull, address);  // the old tail's next was 0 and is now the new node
    } else {
      head_ = address;
    }
    tail_ = address;
    count_++;
    show_ends();
    return true;
  }

  // Remove the head and return its value, or nothing if the list is empty.
  std::optional<int> pop_front() {
    if (head_ == kNull) {
      t_->note("The list is empty");
      return std::nullopt;
    }
    int address = head_;
    int value = memory_.get(kValue, address - 1);
    int after = memory_.get(kLink, address - 1) ^ kNull;  // the head has no node before it
    if (after != kNull) {
      relink(after, address, kNull);
    } else {
      tail_ = kNull;
    }
    head_ = after;
    release(address);
    count_--;
    show_ends();
    return value;
  }

  // Remove the tail and return its value, or nothing if the list is empty.
  std::optional<int> pop_back() {
    if (tail_ == kNull) {
      t_->note("The list is empty");
      return std::nullopt;
    }
    int address = tail_;
    int value = memory_.get(kValue, address - 1);
    int before = memory_.get(kLink, address - 1) ^ kNull;  // the tail has no node after it
    if (before != kNull) {
      relink(before, address, kNull);
    } else {
      head_ = kNull;
    }
    tail_ = before;
    release(address);
    count_--;
    show_ends();
    return value;
  }

  // The values met going from `cur` away from its neighbour `prev`, to the end of the list.
  //
  // At each node the address ahead is prev xor link: knowing where we came from cancels
  // it out of the link and leaves where we go next.
  std::vector<int> walk(int prev, int cur) {
    std::vector<int> values;
    std::vector<int> passed;
    std::string shown;
    int steps = 0;
    while (cur != kNull && steps < count_) {
      if (cur > capacity_ || !used_[static_cast<std::size_t>(cur)]) {
        t_->note("Address " + std::to_string(cur) + " holds no node: the two addresses were not neighbours");
        break;
      }
      t_->set("prev", prev);
      t_->set("cur", cur);
      memory_.mark(kValue, cur - 1, "active");
      values.push_back(memory_.get(kValue, cur - 1));
      shown += (values.size() > 1 ? " " : "") + std::to_string(values.back());
      t_->set("values", shown);
      int link = memory_.get(kLink, cur - 1);
      int ahead = prev ^ link;
      int w = width_;
      t_->set("next", "prev xor link = " + binary(prev, w) + " xor " + binary(link, w) + " = " + binary(ahead, w) +
                          " = " + std::to_string(ahead));
      memory_.mark(kValue, cur - 1, "visited");
      passed.push_back(cur);
      prev = cur;
      cur = ahead;
      steps++;
    }
    for (int address : passed) {
      memory_.mark(kValue, address - 1, "idle");
    }
    for (const char* name : {"prev", "cur", "next"}) {
      t_->set(name, Json());
    }
    return values;
  }

  // Head to tail: start at the head, with 0 as the node before it.
  std::vector<int> forward() {
    t_->note("Forward: start at the head, whose previous address is 0");
    return walk(kNull, head_);
  }

  // Tail to head: the same walk, started from the other end.
  std::vector<int> backward() {
    t_->note("Backward: the same steps, starting at the tail with 0 as the node after it");
    return walk(kNull, tail_);
  }

  // Try to walk from one address alone. Its link mixes two unknown addresses.
  void start(int address) {
    if (address > capacity_ || !used_[static_cast<std::size_t>(address)]) {
      t_->note("Address " + std::to_string(address) + " holds no node");
      return;
    }
    memory_.mark(kValue, address - 1, "active");
    int link = memory_.get(kLink, address - 1);
    int w = width_;
    std::string shown = binary(link, w);
    int pairs = 0;
    for (int a = 0; a < (1 << w); a++) {
      int b = a ^ link;
      if (a <= b && pairs < 4) {
        shown += " = " + binary(a, w) + " xor " + binary(b, w);
        pairs++;
      }
    }
    t_->set("link", shown);
    t_->note("Only address " + std::to_string(address) + ": its link " + std::to_string(link) +
             " is prev xor next, one number for two unknowns, so neither neighbour can be found");
    memory_.mark(kValue, address - 1, "idle");
    t_->set("link", Json());
  }

 private:
  int allocate() {
    int address = free_.front();
    free_.erase(free_.begin());
    used_[static_cast<std::size_t>(address)] = true;
    return address;
  }

  void release(int address) {
    memory_.clear(kValue, address - 1);
    memory_.clear(kLink, address - 1);
    used_[static_cast<std::size_t>(address)] = false;
    free_.insert(free_.begin(), address);
  }

  void show_ends() {
    t_->set("relink", Json());
    t_->set("head", head_);
    t_->set("tail", tail_);
  }

  // Replace neighbour `old` by `fresh` in the link at `address`: link xor old xor fresh.
  void relink(int address, int old, int fresh) {
    int link = memory_.get(kLink, address - 1);
    int w = width_;
    int changed = link ^ old ^ fresh;
    t_->set("relink", binary(link, w) + " xor " + binary(old, w) + " xor " + binary(fresh, w) + " = " + binary(changed, w));
    memory_.set(kLink, address - 1, changed);
  }

  Tracer* t_;
  int capacity_;
  int width_;
  TracedGrid memory_;
  std::vector<int> free_;  // the allocator hands out the first free address
  std::vector<bool> used_;
  int head_ = kNull;
  int tail_ = kNull;
  int count_ = 0;
};

void run(const Json& input, Tracer& t) {
  std::vector<int> addresses;
  for (const Json& address : input["addresses"].as_array()) {
    addresses.push_back(static_cast<int>(address.as_int()));
  }
  XorLinkedList items(t, static_cast<int>(input["capacity"].as_int()), addresses);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "push_front") {
      items.push_front(static_cast<int>(operation[1].as_int()));
    } else if (name == "push_back") {
      items.push_back(static_cast<int>(operation[1].as_int()));
    } else if (name == "pop_front") {
      items.pop_front();
    } else if (name == "pop_back") {
      items.pop_back();
    } else if (name == "forward") {
      items.forward();
    } else if (name == "backward") {
      items.backward();
    } else if (name == "start") {
      items.start(static_cast<int>(operation[1].as_int()));
    } else if (name == "walk") {
      items.walk(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
    }
  }
}

ALGOVIZ_TOPIC("linear/xor-linked-list", run)

}  // namespace
