// Property-based testing and shrinking: instead of hand-picked examples, state a property that must
// hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
// variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
// left is a small counterexample that shows the bug with nothing else in the way.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Meant to return the largest element. The loop stops one short, so it never looks at the last.
int largest_skipping_last(const std::vector<int>& xs) {
  int best = xs[0];
  for (std::size_t i = 1; i + 1 < xs.size(); i++) {
    if (xs[i] > best) best = xs[i];
  }
  return best;
}

// Meant to return the sum. It copies the list into a buffer with room for three numbers first, so
// anything after the third is left out.
int sum_of_first_three(const std::vector<int>& xs) {
  int buffer[3] = {0, 0, 0};
  for (std::size_t i = 0; i < xs.size() && i < 3; i++) buffer[i] = xs[i];
  int total = 0;
  for (int x : buffer) total += x;
  return total;
}

// Meant to sort. It builds the answer by inserting each new value in place, and skips a value it
// has already placed, so repeated values are lost.
std::vector<int> sort_dropping_repeats(const std::vector<int>& xs) {
  std::vector<int> out;
  for (int x : xs) {
    std::size_t at = 0;
    while (at < out.size() && out[at] < x) at++;
    if (at == out.size() || out[at] != x) out.insert(out.begin() + static_cast<std::ptrdiff_t>(at), x);
  }
  return out;
}

// The property of each function under test. True if it holds for this input.
bool holds(const std::string& function, const std::vector<int>& xs) {
  if (function == "largest") {
    const int result = largest_skipping_last(xs);
    for (int x : xs) {
      if (result < x) return false;  // the largest is at least every element
    }
    return true;
  }
  if (function == "sum") {
    const std::vector<int> reversed(xs.rbegin(), xs.rend());
    return sum_of_first_three(xs) == sum_of_first_three(reversed);  // a sum does not depend on the order
  }
  return sort_dropping_repeats(xs).size() == xs.size();  // sorting keeps every element
}

// A list as it is written: [3, 0, 7].
std::string show(const std::vector<int>& xs) {
  std::string text = "[";
  for (std::size_t i = 0; i < xs.size(); i++) text += (i > 0 ? ", " : "") + std::to_string(xs[i]);
  return text + "]";
}

std::vector<std::string> columns(int width) {
  std::vector<std::string> labels;
  for (int c = 0; c < width; c++) labels.push_back(std::to_string(c));
  labels.push_back("holds?");
  return labels;
}

class Search {
 public:
  Search(const std::string& function, int width, Tracer& t)
      : function_(function), t_(t), table_(t.table("candidates", {}, columns(width))), verdict_(width) {}

  int tried() const { return tried_; }

  // Mark the latest candidate that failed: nothing smaller was found.
  void mark_smallest() { table_.mark(last_failing_, verdict_, "done"); }

  // Run the property on a candidate and add it to the table. Return true if the property FAILS.
  bool fails(const std::string& label, const std::vector<int>& xs) {
    tried_++;
    const int row = table_.add_row(label);
    for (int c = 0; c < static_cast<int>(xs.size()); c++) table_.set(row, c, xs[static_cast<std::size_t>(c)]);
    const bool ok = holds(function_, xs);
    table_.set_text(row, verdict_, ok ? "yes" : "no");
    table_.mark(row, verdict_, ok ? "visited" : "target");
    if (!ok) last_failing_ = row;
    return !ok;
  }

  // Try random lists until one breaks the property. Return it, or nothing if `tests` lists all pass.
  std::optional<std::vector<int>> generate(int tests, int max_length, int max_value, Prng& prng) {
    for (int test = 1; test <= tests; test++) {
      const int length = 1 + prng.next_int(max_length);
      std::vector<int> xs;
      for (int k = 0; k < length; k++) xs.push_back(prng.next_int(max_value + 1));
      if (fails("test " + std::to_string(test), xs)) return xs;
    }
    return std::nullopt;
  }

  // Make a failing input smaller, one accepted step at a time, until no step keeps it failing.
  std::vector<int> shrink(std::vector<int> xs) {
    int step = 0;
    bool improved = true;
    while (improved) {
      improved = false;
      std::size_t i = 0;
      while (i < xs.size() && xs.size() > 1) {  // first try leaving each element out
        step++;
        std::vector<int> candidate = xs;
        candidate.erase(candidate.begin() + static_cast<std::ptrdiff_t>(i));
        if (fails("drop " + std::to_string(step), candidate)) {
          xs = candidate;
          improved = true;
          t_.set("smallest failing", show(xs));
        } else {
          i++;
        }
      }
      for (i = 0; i < xs.size(); i++) {  // then try halving each number, for as long as that keeps failing
        while (xs[i] > 0) {
          step++;
          std::vector<int> candidate = xs;
          candidate[i] = xs[i] / 2;
          if (!fails("halve " + std::to_string(step), candidate)) break;
          xs = candidate;
          improved = true;
          t_.set("smallest failing", show(xs));
        }
      }
    }
    return xs;
  }

 private:
  std::string function_;
  Tracer& t_;
  TracedGrid table_;
  int verdict_;            // the column that says whether the property held
  int tried_ = 0;
  int last_failing_ = -1;  // the row of the latest candidate that failed
};

void run(const Json& input, Tracer& t) {
  t.legend("target", "Fails: kept");
  t.legend("visited", "Holds: discarded");
  t.legend("done", "Smallest found");
  const int max_length = static_cast<int>(input["max_length"].as_int());
  const int tests = static_cast<int>(input["tests"].as_int());
  Search search(input["function"].as_string(), max_length, t);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const std::optional<std::vector<int>> failing =
      search.generate(tests, max_length, static_cast<int>(input["max_value"].as_int()), prng);
  if (!failing) {
    t.note("All " + std::to_string(tests) + " random lists satisfy the property. That is no proof: " +
           "the generator may never produce the input that breaks it");
    return;
  }
  t.set("smallest failing", show(*failing));
  t.note("Test " + std::to_string(search.tried()) + " breaks the property with " + show(*failing) +
         ". Now shrink it: keep any smaller list that still fails");
  const std::vector<int> smallest = search.shrink(*failing);
  search.mark_smallest();
  t.note("No smaller variant of " + show(smallest) + " fails: it is the counterexample to report, after " +
         std::to_string(search.tried()) + " lists tried");
}

ALGOVIZ_TOPIC("agents/property-based-shrinking", run)

}  // namespace
