// Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
// only when the page was the sole target of its pointers does the directory double.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kMaxDepth = 4;  // the directory never grows past 2^4 = 16 slots
const std::string kPageNames = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

// The value in base 2, padded with zeros to at least `width` digits.
std::string binary(int value, int width) {
  std::string digits;
  while (value > 0 || static_cast<int>(digits.size()) < width) {
    digits.insert(digits.begin(), static_cast<char>('0' + value % 2));
    value /= 2;
  }
  return digits.empty() ? "0" : digits;
}

std::string page_name(int page) { return std::string(1, kPageNames[static_cast<std::size_t>(page)]); }

std::vector<std::string> page_names(int pages) {
  std::vector<std::string> names;
  for (int page = 0; page < pages; page++) {
    names.push_back(page_name(page));
  }
  return names;
}

// A set of non-negative integers kept in pages of `capacity` keys each.
//
// The directory has 2^depth slots. Slot s points to the page holding every key whose last
// `depth` bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
// agree with it in their last d bits. The hash of a key is the key itself, so the bits that
// choose a slot are plain to see.
class ExtendibleHashTable {
 public:
  ExtendibleHashTable(Tracer& t, int capacity, int pages)
      : t_(&t),
        capacity_(capacity),
        local_(static_cast<std::size_t>(pages), 0),
        directory_(t.buckets("directory", 2)),
        pages_(t.buckets("pages", pages, page_names(pages))) {
    local_[0] = 1;
    local_[1] = 1;
    for (int slot = 0; slot < 2; slot++) {
      directory_.put(slot, slot, 1, page_name(slot));
    }
    t.set("global depth", depth_);
  }

  // The directory slot of a key: its last `depth` bits.
  int slot_of(int key) const { return key % (1 << depth_); }

  bool contains(int key) { return find_in(locate(key), key); }

  // Add a key. Returns false if it was already there or there was no room to split.
  bool add(int key) {
    while (true) {
      int page = locate(key);
      if (find_in(page, key)) {
        return false;
      }
      if (pages_.size(page) < capacity_) {
        pages_.put(page, key);
        return true;
      }
      if (!split(page)) {
        return false;
      }
    }
  }

 private:
  // Follow the key's directory slot to its page.
  int locate(int key) {
    int slot = slot_of(key);
    std::string bits = depth_ == 1 ? "bit" : "bits";
    t_->set("hash", std::to_string(key) + " = " + binary(key, depth_) + ", last " + std::to_string(depth_) + " " + bits +
                        " " + binary(slot, depth_) + " -> slot " + std::to_string(slot));
    directory_.probe(slot);
    int page = directory_.peek_key(slot, 0);
    pages_.probe(page);
    return page;
  }

  // Compare the key with every key in the page.
  bool find_in(int page, int key) {
    for (int i = 0; i < pages_.size(page); i++) {
      if (pages_.key(page, i) == key) {
        return true;
      }
    }
    return false;
  }

  // Twice as many slots: slot s + 2^depth points where slot s does.
  void double_directory() {
    int old = 1 << depth_;
    std::vector<int> targets;
    for (int slot = 0; slot < old; slot++) {
      targets.push_back(directory_.peek_key(slot, 0));
    }
    depth_++;
    t_->note("The page's local depth equals the global depth: double the directory to " + std::to_string(2 * old) + " slots");
    directory_.resize(2 * old);
    for (int slot = 0; slot < 2 * old; slot++) {
      int page = targets[static_cast<std::size_t>(slot % old)];
      directory_.put(slot, page, local_[static_cast<std::size_t>(page)], page_name(page));
    }
    t_->set("global depth", depth_);
  }

  // Split a full page in two by one more bit of its keys. Returns false if there is no room.
  bool split(int page) {
    int& local = local_[static_cast<std::size_t>(page)];
    if (local == depth_) {
      if (depth_ == kMaxDepth) {
        t_->note("Page " + page_name(page) + " is full and the directory may not grow past " + std::to_string(1 << kMaxDepth) +
                 " slots");
        return false;
      }
      double_directory();
    } else {
      t_->note("Page " + page_name(page) + " has local depth " + std::to_string(local) + ", less than the global depth " +
               std::to_string(depth_) + ": it splits without the directory growing");
    }
    if (used_ == pages_.count()) {
      t_->note("Page " + page_name(page) + " is full and there is no free page to split it into");
      return false;
    }
    int fresh = used_++;
    int bit = local;  // the bit that now tells the two pages apart
    local = bit + 1;
    local_[static_cast<std::size_t>(fresh)] = bit + 1;
    t_->note("Split page " + page_name(page) + ": keys with bit " + std::to_string(bit) + " set move to page " +
             page_name(fresh) + ", and both have local depth " + std::to_string(bit + 1));
    int i = 0;
    while (i < pages_.size(page)) {
      int moving = pages_.key(page, i);
      if ((moving >> bit) % 2 == 1) {
        pages_.remove(page, i);
        pages_.put(fresh, moving);
      } else {
        i++;
      }
    }
    // Of the slots that pointed to the old page, those with the new bit set now point to the new one.
    for (int slot = 0; slot < (1 << depth_); slot++) {
      if (directory_.peek_key(slot, 0) == page) {
        if ((slot >> bit) % 2 == 1) {
          directory_.remove(slot, 0);
          directory_.put(slot, fresh, bit + 1, page_name(fresh));
        } else {
          directory_.set_value(slot, 0, bit + 1);
        }
      }
    }
    return true;
  }

  Tracer* t_;
  int capacity_;
  int depth_ = 1;  // the global depth: the directory has 2^depth slots
  std::vector<int> local_;  // the local depth of every page
  int used_ = 2;  // pages A and B to start with; the rest are free
  TracedBuckets directory_;
  TracedBuckets pages_;
};

void run(const Json& input, Tracer& t) {
  ExtendibleHashTable table(t, static_cast<int>(input["capacity"].as_int()), static_cast<int>(input["pages"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "add") {
      table.add(key);
    } else if (name == "contains") {
      table.contains(key);
    }
  }
}

ALGOVIZ_TOPIC("hashing/extendible-hashing", run)

}  // namespace
