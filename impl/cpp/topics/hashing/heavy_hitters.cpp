// Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
// the number of different items. Misra-Gries decrements every counter when a new item finds none
// free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
// more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
// of the same size is computed for comparison.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int ITEM = 0, COUNT = 1, OVER = 2;  // the columns of the counter tables
const std::int64_t PRIME = 2147483647;  // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
const std::int64_t A[] = {742938285, 950706376};
const std::int64_t B[] = {11, 23};

std::vector<std::string> slot_names(int k) {
  std::vector<std::string> names;
  for (int slot = 0; slot < k; slot++) names.push_back(std::to_string(slot + 1));
  return names;
}

// k counters, each holding an item and a count that is never more than the item's true count.
class MisraGries {
 public:
  MisraGries(int k, Tracer& t)
      : t_(&t), table_(t.table("Misra-Gries", slot_names(k), {"item", "count"})), items_(k, ""), counts_(k, 0) {}

  void add(const std::string& item) {
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      if (items_[slot] == item) {
        counts_[slot]++;
        table_.set(static_cast<int>(slot), COUNT, counts_[slot]);
        return;
      }
    }
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      if (items_[slot].empty()) {
        items_[slot] = item;
        counts_[slot] = 1;
        table_.set_text(static_cast<int>(slot), ITEM, item);
        table_.set(static_cast<int>(slot), COUNT, 1);
        return;
      }
    }
    // No counter for it and none free: the item and one occurrence of every counted item cancel out.
    rounds++;
    t_->set("decrement rounds", rounds);
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      counts_[slot]--;
      if (counts_[slot] == 0) {
        items_[slot] = "";
        table_.clear(static_cast<int>(slot), ITEM);
        table_.clear(static_cast<int>(slot), COUNT);
      } else {
        table_.set(static_cast<int>(slot), COUNT, counts_[slot]);
      }
    }
  }

  int estimate(const std::string& item) const {
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      if (items_[slot] == item) return counts_[slot];
    }
    return 0;
  }

  int rounds = 0;  // how often every counter was decremented: the most any count is too low

 private:
  Tracer* t_;
  TracedGrid table_;
  std::vector<std::string> items_;  // "" is a free counter
  std::vector<int> counts_;
};

// k counters that are never too low: a newcomer takes over the smallest counter and its count.
class SpaceSaving {
 public:
  SpaceSaving(int k, Tracer& t)
      : table_(t.table("Space-Saving", slot_names(k), {"item", "count", "over"})),
        items_(k, ""),
        counts_(k, 0),
        over_(k, 0) {}

  void add(const std::string& item) {
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      if (items_[slot] == item) {
        counts_[slot]++;
        table_.set(static_cast<int>(slot), COUNT, counts_[slot]);
        return;
      }
    }
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      if (items_[slot].empty()) {
        items_[slot] = item;
        counts_[slot] = 1;
        table_.set_text(static_cast<int>(slot), ITEM, item);
        table_.set(static_cast<int>(slot), COUNT, 1);
        table_.set(static_cast<int>(slot), OVER, 0);
        return;
      }
    }
    std::size_t smallest = 0;
    for (std::size_t slot = 1; slot < items_.size(); slot++) {
      if (counts_[slot] < counts_[smallest]) smallest = slot;
    }
    // The newcomer may have been seen before, up to that many times, while it held no counter.
    items_[smallest] = item;
    over_[smallest] = counts_[smallest];
    counts_[smallest]++;
    table_.set_text(static_cast<int>(smallest), ITEM, item);
    table_.set(static_cast<int>(smallest), COUNT, counts_[smallest]);
    table_.set(static_cast<int>(smallest), OVER, over_[smallest]);
  }

  // The item's count, or -1 if it holds no counter (it was seen at most the smallest count times).
  int estimate(const std::string& item) const {
    for (std::size_t slot = 0; slot < items_.size(); slot++) {
      if (items_[slot] == item) return counts_[slot];
    }
    return -1;
  }

 private:
  TracedGrid table_;
  std::vector<std::string> items_;
  std::vector<int> counts_;
  std::vector<int> over_;  // how much of the count may belong to the items that held the counter before
};

std::int64_t code_of(const std::string& word) {
  std::int64_t h = 0;
  for (char letter : word) h = (h * 31 + static_cast<unsigned char>(letter)) & 0x7FFFFFFF;
  return h;
}

// A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts.
int count_min(const std::vector<std::string>& stream, int width, const std::string& item) {
  int best = static_cast<int>(stream.size());
  for (int row = 0; row < 2; row++) {
    std::int64_t column = ((A[row] * code_of(item) + B[row]) % PRIME) % width;
    int counter = 0;
    for (const std::string& seen : stream) {
      if (((A[row] * code_of(seen) + B[row]) % PRIME) % width == column) counter++;
    }
    best = std::min(best, counter);
  }
  return best;
}

std::string join(const std::vector<std::string>& parts) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); i++) out += (i > 0 ? ", " : "") + parts[i];
  return out;
}

void run(const Json& input, Tracer& t) {
  int k = static_cast<int>(input["counters"].as_int());
  std::vector<std::string> items;
  for (const Json& item : input["stream"].as_array()) items.push_back(item.as_string());
  t.legend("target", "Heavy");
  TracedSymbolQueue stream = t.symbol_queue("stream");
  for (const std::string& item : items) stream.push(item);
  MisraGries misra_gries(k, t);
  SpaceSaving space_saving(k, t);
  int n = static_cast<int>(items.size());
  t.set("threshold", "more than " + std::to_string(n) + "/" + std::to_string(k + 1));
  while (!stream.empty()) {
    std::string item = stream.pop();
    misra_gries.add(item);
    space_saving.add(item);
  }

  // Compare with the exact counts, which take a counter for every different item.
  std::vector<std::string> distinct;
  for (const std::string& item : items) {
    if (std::find(distinct.begin(), distinct.end(), item) == distinct.end()) distinct.push_back(item);
  }
  TracedGrid compare = t.table("counts", distinct, {"exact", "Misra-Gries", "Space-Saving", "Count-Min"});
  std::vector<std::string> heavy;
  for (int row = 0; row < static_cast<int>(distinct.size()); row++) {
    const std::string& item = distinct[static_cast<std::size_t>(row)];
    int exact = static_cast<int>(std::count(items.begin(), items.end(), item));
    compare.set(row, 0, exact);
    compare.set(row, 1, misra_gries.estimate(item));
    int saved = space_saving.estimate(item);
    if (saved >= 0) {
      compare.set(row, 2, saved);
    } else {
      compare.set_text(row, 2, "-");
    }
    compare.set(row, 3, count_min(items, k, item));
    if (exact * (k + 1) > n) {
      compare.mark(row, 0, "target");
      heavy.push_back(item + " (" + std::to_string(exact) + ")");
    }
  }
  std::string ratio = std::to_string(n) + "/" + std::to_string(k + 1);
  if (!heavy.empty()) {
    t.note("Seen more than " + ratio + " times, so certain to hold a Misra-Gries counter: " + join(heavy));
  } else {
    t.note("No item is seen more than " + ratio + " times: the counters promise nothing");
  }
  t.note("Misra-Gries counts are at most " + std::to_string(misra_gries.rounds) +
         " too low; Space-Saving counts at most 'over' too high");
}

ALGOVIZ_TOPIC("hashing/heavy-hitters", run)

}  // namespace
