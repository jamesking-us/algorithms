// A Count-Min sketch: a small table of counters that says how often each item of a stream
// has occurred, never too low and seldom much too high, without storing the items.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr std::int64_t kPrime = 2147483647;  // 2^31 - 1
// Row r hashes with ((kA[r] * code + kB[r]) mod kPrime) mod columns: a different function for each row.
constexpr std::int64_t kA[] = {742938285, 950706376, 1226874159, 62089911};
constexpr std::int64_t kB[] = {11, 23, 37, 59};

// A number computed from every letter of the word, in order.
std::int64_t code_of(const std::string& word) {
  std::int64_t h = 0;
  for (char letter : word) {
    h = (h * 31 + static_cast<unsigned char>(letter)) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return h;
}

std::vector<std::string> row_names(int rows) {
  std::vector<std::string> names;
  for (int row = 0; row < rows; ++row) {
    names.push_back("h" + std::to_string(row + 1));
  }
  return names;
}

std::vector<std::string> column_names(int columns) {
  std::vector<std::string> names;
  for (int column = 0; column < columns; ++column) {
    names.push_back(std::to_string(column));
  }
  return names;
}

// Counts of the items of a stream, in `rows` rows of `columns` counters. At most four rows.
class CountMinSketch {
 public:
  CountMinSketch(Tracer& t, int rows, int columns)
      : t_(&t),
        rows_(rows),
        columns_(columns),
        counters_(t.table("counters", row_names(rows), column_names(columns))) {}  // an empty cell is a counter at zero

  // The hash function of a row: which of the row's counters belongs to the word.
  int column(int row, const std::string& word) const {
    return static_cast<int>(((kA[row] * code_of(word) + kB[row]) % kPrime) % columns_);
  }

  // Count one more occurrence of the word: add one to its counter in every row.
  void add(const std::string& word) {
    const std::vector<int>& columns = locate(word);
    for (int row = 0; row < rows_; ++row) {
      counters_.set(row, columns[row], counters_.value(row, columns[row]) + 1);
    }
  }

  // How often the word was added: the smallest of its counters. Never less than the truth.
  int estimate(const std::string& word) {
    const std::vector<int>& columns = locate(word);
    int smallest = counters_.get(0, columns[0]);
    std::string seen = std::to_string(smallest);
    for (int row = 1; row < rows_; ++row) {
      int count = counters_.get(row, columns[row]);
      seen += ", " + std::to_string(count);
      if (count < smallest) {
        smallest = count;
      }
    }
    t_->set("estimate", "min(" + seen + ") = " + std::to_string(smallest));
    return smallest;
  }

 private:
  // Hash the word once for each row and mark its counter in every row.
  const std::vector<int>& locate(const std::string& word) {
    for (std::size_t row = 0; row < touched_.size(); ++row) {
      counters_.mark(static_cast<int>(row), touched_[row], "idle");
    }
    touched_.clear();
    std::string listed;
    for (int row = 0; row < rows_; ++row) {
      touched_.push_back(column(row, word));
      listed += (row > 0 ? ", " : "") + std::to_string(touched_.back());
    }
    t_->set("hash", word + ": columns " + listed);
    for (int row = 0; row < rows_; ++row) {
      counters_.mark(row, touched_[row], "active");
    }
    return touched_;
  }

  Tracer* t_;
  int rows_;
  int columns_;
  TracedGrid counters_;
  std::vector<int> touched_;  // the columns marked for the last item, one in each row
};

void run(const Json& input, Tracer& t) {
  CountMinSketch sketch(t, static_cast<int>(input["rows"].as_int()), static_cast<int>(input["columns"].as_int()));
  std::map<std::string, int> truth;  // the exact counts, which the sketch exists to avoid storing
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "add") {
      sketch.add(word);
      truth[word] += 1;
    } else if (name == "estimate") {
      int estimate = sketch.estimate(word);
      auto found = truth.find(word);
      int count = found == truth.end() ? 0 : found->second;
      std::string report =
          word + ": the estimate is " + std::to_string(estimate) + " and the true count is " + std::to_string(count);
      if (estimate == count) {
        t.note(report + ": exact");
      } else {
        t.note(report + ": " + std::to_string(estimate - count) + " too high");
      }
    }
  }
}

ALGOVIZ_TOPIC("hashing/count-min-sketch", run)

}  // namespace
