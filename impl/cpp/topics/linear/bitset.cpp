// Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
// testing touch one bit; union, intersection and difference combine a whole word at a time.
#include <bit>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kWord = 8;       // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
constexpr int kValue = kWord;  // the table's last column holds each word as a number
const std::vector<std::string> kNames = {"A", "B", "C"};

// Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.
//
// Each set is `words` rows of the table, one per word. Element x lives in word x / kWord, at bit
// x % kWord; the row shows the word's bits, the highest on the left, and then the word as a number.
class Bitsets {
 public:
  Bitsets(Tracer& t, int universe, const std::vector<int>& a, const std::vector<int>& b)
      : t_(&t), words_((universe + kWord - 1) / kWord), table_(t.grid("bits", spec(a, b))) {}

  int words() const { return words_; }

  // Set bit x % kWord of word x / kWord.
  void add(int s, int x) {
    int row = row_of(s, x / kWord);
    int word = table_.get(row, kValue);
    store(row, word | (1 << (x % kWord)));
    mark(row, x % kWord, "active");
  }

  // Clear bit x % kWord of word x / kWord: AND with a mask that has every other bit set.
  void remove(int s, int x) {
    int row = row_of(s, x / kWord);
    int word = table_.get(row, kValue);
    store(row, word & ~(1 << (x % kWord)));
    mark(row, x % kWord, "active");
  }

  // Test bit x % kWord of word x / kWord.
  bool contains(int s, int x) {
    int row = row_of(s, x / kWord);
    int word = table_.get(row, kValue);
    bool found = ((word >> (x % kWord)) & 1) == 1;
    mark(row, x % kWord, found ? "path" : "rejected");
    return found;
  }

  // C = A | B, A & B or A & ~B, one word at a time: a single instruction covers kWord elements.
  void combine(const std::string& operation) {
    for (int w = 0; w < words_; w++) {
      int a = table_.get(row_of(0, w), kValue);
      int b = table_.get(row_of(1, w), kValue);
      int word;
      if (operation == "union") {
        word = a | b;
      } else if (operation == "intersection") {
        word = a & b;
      } else {
        word = a & ~b;
      }
      store(row_of(2, w), word);
    }
  }

  // The number of elements: in each word, clear the lowest set bit until none is left.
  int count(int s) {
    int total = 0;
    for (int w = 0; w < words_; w++) {
      int row = row_of(s, w);
      int word = table_.get(row, kValue);
      while (word != 0) {
        int bit = std::countr_zero(static_cast<unsigned>(word));  // the number of zeros below the lowest set bit
        mark(row, bit, "done");
        word &= word - 1;  // subtracting 1 turns the lowest set bit off and the zeros below it on
        total++;
        t_->set("count", total);
      }
    }
    return total;
  }

  void clear_marks() {
    for (const auto& [row, column] : marked_) {
      table_.mark(row, column, "idle");
    }
    marked_.clear();
  }

 private:
  int row_of(int s, int w) const { return s * words_ + w; }
  static int column(int bit) { return kWord - 1 - bit; }

  // The table as it starts: A and B from their members, C empty.
  Json spec(const std::vector<int>& a, const std::vector<int>& b) const {
    std::vector<int> words(static_cast<std::size_t>(3 * words_), 0);
    for (int x : a) words[static_cast<std::size_t>(row_of(0, x / kWord))] |= 1 << (x % kWord);
    for (int x : b) words[static_cast<std::size_t>(row_of(1, x / kWord))] |= 1 << (x % kWord);
    Json::Array values;
    for (int word : words) {
      Json::Array cells;
      for (int bit = kWord - 1; bit >= 0; bit--) {
        if (((word >> bit) & 1) != 0) {
          cells.emplace_back(1);
        } else {
          cells.emplace_back(nullptr);  // a 0 bit is shown as an empty cell
        }
      }
      cells.emplace_back(word);
      values.emplace_back(std::move(cells));
    }
    std::vector<std::string> rows;
    for (const std::string& name : kNames) {
      for (int w = 0; w < words_; w++) rows.push_back(name + " word " + std::to_string(w));
    }
    std::vector<std::string> columns;
    for (int bit = kWord - 1; bit >= 0; bit--) columns.push_back(std::to_string(bit));
    columns.push_back("value");
    return Json(Json::Object{{"values", Json(std::move(values))}, {"row_labels", Json(rows)}, {"col_labels", Json(columns)}});
  }

  // Write a word back, and show each bit that changed.
  void store(int row, int word) {
    int old = table_.value(row, kValue);
    table_.set(row, kValue, word);
    for (int bit = 0; bit < kWord; bit++) {
      int mask = 1 << bit;
      if ((old & mask) != (word & mask)) {
        if ((word & mask) != 0) {
          table_.set(row, column(bit), 1);
        } else {
          table_.clear(row, column(bit));
        }
      }
    }
  }

  void mark(int row, int bit, std::string_view state) {
    table_.mark(row, column(bit), state);
    marked_.emplace_back(row, column(bit));
  }

  Tracer* t_;
  int words_;
  TracedGrid table_;
  std::vector<std::pair<int, int>> marked_;
};

int index_of(const std::string& name) {
  for (int s = 0; s < 3; s++) {
    if (kNames[static_cast<std::size_t>(s)] == name) return s;
  }
  return -1;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Changed");
  t.legend("path", "Present");
  t.legend("rejected", "Absent");
  t.legend("done", "Counted");
  Bitsets sets(t, static_cast<int>(input["universe"].as_int()), input["a"].as_int_vector(), input["b"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    sets.clear_marks();
    const std::string& name = operation[0].as_string();
    if (name == "union" || name == "intersection" || name == "difference") {
      std::string symbol = name == "union" ? "A | B" : name == "intersection" ? "A & B" : "A & ~B";
      t.note("C = " + symbol + ": " + std::to_string(sets.words()) + " word operations");
      sets.combine(name);
      continue;
    }
    const std::string& set_name = operation[1].as_string();
    int s = index_of(set_name);
    if (name == "add") {
      sets.add(s, static_cast<int>(operation[2].as_int()));
    } else if (name == "remove") {
      sets.remove(s, static_cast<int>(operation[2].as_int()));
    } else if (name == "contains") {
      int x = static_cast<int>(operation[2].as_int());
      bool found = sets.contains(s, x);
      t.note(std::to_string(x) + " is " + (found ? "" : "not ") + "in " + set_name);
    } else {
      int total = sets.count(s);
      t.note(set_name + " has " + std::to_string(total) + " elements");
    }
  }
}

ALGOVIZ_TOPIC("linear/bitset", run)

}  // namespace
