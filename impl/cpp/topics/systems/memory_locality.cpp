// The same values added up twice: once from an array, once from a linked list. Both walks visit every value
// once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
// a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
// several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
// need a fetch for every node. How many depends on where the nodes are, which the input decides.
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kValue = 0, kNext = 1;  // the first two words of a node; any others are never read here
constexpr int kEnd = -1;              // the next address of the last node
constexpr int kWords = 0, kUsed = 1;  // columns of the cache table

struct Word {
  int value;
  std::string text;  // how to show it
};

template <typename T>
int index_of(const std::vector<T>& items, const T& wanted) {
  return static_cast<int>(std::find(items.begin(), items.end(), wanted) - items.begin());
}

std::string span(int number, int line) {
  return std::to_string(number * line) + "-" + std::to_string(number * line + line - 1);
}

std::vector<int> lines_of(const std::map<int, Word>& contents, int line) {
  std::set<int> numbers;
  for (const auto& [address, word] : contents) numbers.insert(address / line);
  return {numbers.begin(), numbers.end()};
}

std::vector<std::string> spans(const std::vector<int>& numbers, int line) {
  std::vector<std::string> names;
  for (int number : numbers) names.push_back(span(number, line));
  return names;
}

std::vector<std::string> numbered(const std::string& before, int count) {
  std::vector<std::string> names;
  for (int k = 0; k < count; k++) names.push_back(before + std::to_string(k));
  return names;
}

// The words the walks can read, and a fully associative cache of `capacity` lines of `line` words in front.
class Memory {
 public:
  int reads = 0;
  int hits = 0;
  int misses = 0;

  Memory(std::map<int, Word> contents, int line, int capacity, Tracer& t)
      : t_(t), contents_(std::move(contents)), line_(line), capacity_(capacity), numbers_(lines_of(contents_, line)),
        grid_(t.table("memory", spans(numbers_, line), numbered("+", line))), table_(show_contents()),
        held_(static_cast<std::size_t>(capacity), -1), used_(static_cast<std::size_t>(capacity), -1) {}

  // Begin a walk with an empty cache and the counters at zero.
  void start() {
    for (int slot = 0; slot < capacity_; slot++) {
      const auto at = static_cast<std::size_t>(slot);
      if (held_[at] != -1) {
        held_[at] = -1;
        used_[at] = -1;
        table_.clear(slot, kWords);
        table_.clear(slot, kUsed);
        table_.mark(slot, kWords, "idle");
      }
    }
    reads = hits = misses = 0;
    t_.set("reads", 0);
    t_.set("hits", 0);
    t_.set("misses", 0);
  }

  // Read one word, through the cache.
  int read(int address) {
    const int number = address / line_;
    const int row = index_of(numbers_, number);
    const std::string name = std::to_string(address);
    grid_.get(row, address % line_);
    reads++;
    t_.set("reads", reads);
    touched_.insert(address);
    int slot = index_of(held_, number);
    std::string state;
    if (slot < capacity_) {
      state = "done";
      hits++;
      t_.set("hits", hits);
      grid_.mark(row, address % line_, state);
      explain("hit", "Word " + name + " is already in the cache: a hit, with no trip to memory");
    } else {
      state = "frontier";
      misses++;
      t_.set("misses", misses);
      grid_.mark(row, address % line_, state);
      explain("miss", "Word " + name + " is not in the cache: a miss. Memory answers with the whole line, words " +
                          span(number, line_));
      slot = fetch(number, row);
    }
    used_[static_cast<std::size_t>(slot)] = reads;
    table_.set(slot, kUsed, reads);
    table_.mark(slot, kWords, state);
    return contents_.at(address).value;
  }

 private:
  // Fill in the memory table, then make the empty cache table.
  TracedGrid show_contents() {
    for (const auto& [address, word] : contents_) {
      grid_.set_text(index_of(numbers_, address / line_), address % line_, word.text);
    }
    return t_.table("cache", numbered("slot ", capacity_), {"words", "last use"});
  }

  // Say something the first time it happens.
  void explain(const std::string& topic, const std::string& text) {
    if (explained_.insert(topic).second) t_.note(text);
  }

  // Bring a line into the slot least recently used. Returns the slot.
  int fetch(int number, int row) {
    const auto oldest = std::min_element(used_.begin(), used_.end());  // an empty slot has never been used
    const int slot = static_cast<int>(oldest - used_.begin());
    const int evicted = held_[static_cast<std::size_t>(slot)];
    if (evicted != -1) {
      explain("full", "The cache is full: words " + span(evicted, line_) + ", the least recently used, make room for " +
                          span(number, line_));
    }
    held_[static_cast<std::size_t>(slot)] = number;
    table_.set_text(slot, kWords, span(number, line_));
    for (int k = 0; k < line_; k++) {
      if (touched_.insert(number * line_ + k).second) grid_.mark(row, k, "visited");
    }
    return slot;
  }

  Tracer& t_;
  std::map<int, Word> contents_;  // address -> the word
  int line_;
  int capacity_;
  std::vector<int> numbers_;  // the lines that hold anything
  TracedGrid grid_;
  TracedGrid table_;
  std::vector<int> held_;   // the line in each slot, -1 while it is empty
  std::vector<int> used_;   // the read that last used each slot
  std::set<int> touched_;  // addresses that already have a mark
  std::set<std::string> explained_;
};

// Element i is at start + i, so the address needs no reading.
int sum_array(Memory& memory, int start, int size, TracedPlot& chart, Tracer& t) {
  int total = 0;
  t.set("sum", total);
  for (int i = 0; i < size; i++) {
    t.set("address", start + i);
    total += memory.read(start + i);
    t.set("sum", total);
    chart.add("array", i + 1, memory.misses);
  }
  return total;
}

// Each node must be read to learn where the next one is.
int sum_list(Memory& memory, int head, TracedPlot& chart, Tracer& t) {
  int total = 0;
  t.set("sum", total);
  int visited = 0;
  int node = head;
  while (node != kEnd) {
    t.set("address", node);
    total += memory.read(node + kValue);
    t.set("sum", total);
    node = memory.read(node + kNext);
    visited++;
    chart.add("linked list", visited, memory.misses);
  }
  return total;
}

// The array from address 0, and node k of the list at address nodes[k].
std::map<int, Word> lay_out(const std::vector<int>& values, const std::vector<int>& nodes, int node_words) {
  std::map<int, Word> contents;
  for (std::size_t k = 0; k < values.size(); k++) {
    const Word word{values[k], std::to_string(values[k])};
    const int after = k + 1 < nodes.size() ? nodes[k + 1] : kEnd;
    contents[static_cast<int>(k)] = word;
    contents[nodes[k] + kValue] = word;
    contents[nodes[k] + kNext] = {after, after == kEnd ? "end" : "→" + std::to_string(after)};
    for (int extra = 2; extra < node_words; extra++) contents[nodes[k] + extra] = {0, "other"};
  }
  return contents;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Hit");
  t.legend("frontier", "Miss");
  t.legend("visited", "Came with the line");
  const std::vector<int> values = input["values"].as_int_vector();
  const std::vector<int> nodes = input["nodes"].as_int_vector();
  const int node_words = static_cast<int>(input["node_words"].as_int());
  const int line = static_cast<int>(input["line"].as_int());
  const int lines = static_cast<int>(input["lines"].as_int());
  const int size = static_cast<int>(values.size());
  Memory memory(lay_out(values, nodes, node_words), line, lines, t);
  TracedPlot chart = t.plot("misses so far", {"array", "linked list"}, "elements visited", "misses");
  chart.add("array", 0, 0);
  chart.add("linked list", 0, 0);
  memory.start();
  t.note("Each row of memory is one line: " + std::to_string(line) +
         " words that are fetched together, named by their addresses. First the array: " + std::to_string(size) +
         " values side by side from address 0");
  const int array_sum = sum_array(memory, 0, size, chart, t);
  const int array_reads = memory.reads;
  const int array_misses = memory.misses;
  memory.start();
  const std::string unread = node_words > 2 ? ", and the walk does not need the rest" : "";
  t.note("Now the linked list, with the cache empty again: the same " + std::to_string(size) + " values in nodes of " +
         std::to_string(node_words) + " words. The first word is the value, the second is the address of the next node" +
         unread + ". The first node is at " + std::to_string(nodes[0]));
  const int list_sum = sum_list(memory, nodes[0], chart, t);
  t.note("Array: sum " + std::to_string(array_sum) + ", reads " + std::to_string(array_reads) + ", misses " +
         std::to_string(array_misses) + ". Linked list: sum " + std::to_string(list_sum) + ", reads " +
         std::to_string(memory.reads) + ", misses " + std::to_string(memory.misses));
}

ALGOVIZ_TOPIC("systems/memory-locality", run)

}  // namespace
