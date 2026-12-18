// Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
// to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
// chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
// finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
// certain elements in a certain order.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Stand-in for running the program: it fails when the elements of `trigger` all occur in the input, in
// that order, with anything in between.
bool fails(const std::vector<std::string>& candidate, const std::vector<std::string>& trigger) {
  std::size_t matched = 0;
  for (const std::string& element : candidate) {
    if (matched < trigger.size() && element == trigger[matched]) matched++;
  }
  return matched == trigger.size();
}

std::vector<std::string> columns(std::size_t count) {
  std::vector<std::string> labels;
  for (std::size_t i = 0; i < count; i++) labels.push_back(std::to_string(i + 1));
  labels.push_back("fails?");
  return labels;
}

class Reducer {
 public:
  Reducer(const std::vector<std::string>& elements, const std::vector<std::string>& trigger, Tracer& t)
      : elements_(elements),
        trigger_(trigger),
        t_(t),
        table_(t.table("tests", {}, columns(elements.size()))),
        verdict_(static_cast<int>(elements.size())) {}

  int tests() const { return tests_; }

  // Mark the smallest failing input: the latest test that failed.
  void mark_smallest(const std::vector<int>& kept) {
    for (const int i : kept) table_.mark(smallest_, i, "done");
    table_.mark(smallest_, verdict_, "done");
  }

  // Run the program on the elements numbered in `kept`, a part of the `current` input, and add the
  // test to the table. Return true if the program still fails. An input that has passed before is not
  // run again.
  bool test(const std::string& label, const std::vector<int>& kept, const std::vector<int>& current) {
    if (std::find(passed_.begin(), passed_.end(), kept) != passed_.end()) return false;
    const int row = table_.add_row(label);
    std::size_t at = 0;
    std::vector<std::string> candidate;
    for (const int i : current) {
      if (at < kept.size() && kept[at] == i) {
        table_.set_text(row, i, elements_[static_cast<std::size_t>(i)]);
        candidate.push_back(elements_[static_cast<std::size_t>(i)]);
        at++;
      } else {
        table_.mark(row, i, "rejected");
      }
    }
    const bool failed = fails(candidate, trigger_);
    tests_++;
    t_.set("tests run", tests_);
    table_.set_text(row, verdict_, failed ? "yes" : "no");
    table_.mark(row, verdict_, failed ? "target" : "visited");
    if (failed) {
      smallest_ = row;
      t_.set("smallest failing", static_cast<int>(kept.size()));
    } else {
      passed_.push_back(kept);
    }
    return failed;
  }

  // Reduce the input to elements that are all needed. Return their numbers; removing any one of them
  // makes the failure go away.
  std::vector<int> ddmin() {
    std::vector<int> current;
    for (int i = 0; i < verdict_; i++) current.push_back(i);
    int pieces = 2;  // how many chunks the input is cut into
    while (current.size() >= 2) {
      const int size = static_cast<int>(current.size());
      std::vector<std::vector<int>> chunks;
      for (int k = 0; k < pieces; k++) {
        chunks.emplace_back(current.begin() + k * size / pieces, current.begin() + (k + 1) * size / pieces);
      }
      bool reduced = false;
      for (int k = 0; k < pieces; k++) {  // does one chunk fail alone?
        const std::vector<int>& chunk = chunks[static_cast<std::size_t>(k)];
        if (test("only " + std::to_string(k + 1) + " of " + std::to_string(pieces), chunk, current)) {
          current = chunk;
          pieces = 2;
          reduced = true;
          break;
        }
      }
      if (!reduced && pieces > 2) {  // does the input fail without one chunk? (With two chunks that is the other chunk.)
        for (int k = 0; k < pieces; k++) {
          const std::vector<int>& chunk = chunks[static_cast<std::size_t>(k)];
          std::vector<int> rest;
          for (const int i : current) {
            if (std::find(chunk.begin(), chunk.end(), i) == chunk.end()) rest.push_back(i);
          }
          if (test("drop " + std::to_string(k + 1) + " of " + std::to_string(pieces), rest, current)) {
            current = rest;
            pieces--;
            reduced = true;
            break;
          }
        }
      }
      if (!reduced) {
        if (pieces >= static_cast<int>(current.size())) break;  // every chunk is one element, and none can go
        pieces = std::min(2 * pieces, static_cast<int>(current.size()));
      }
    }
    return current;
  }

 private:
  std::vector<std::string> elements_;
  std::vector<std::string> trigger_;
  Tracer& t_;
  TracedGrid table_;
  int verdict_;  // the column that says whether the program failed
  int tests_ = 0;
  std::vector<std::vector<int>> passed_;  // the inputs already seen to pass, which need no second run
  int smallest_ = -1;  // the row of the smallest failing input so far
};

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Left out of this test");
  t.legend("target", "Still fails: keep this input");
  t.legend("visited", "Passes: put it back");
  t.legend("done", "Smallest failing input");
  const std::vector<std::string> elements = strings(input["elements"]);
  Reducer reducer(elements, strings(input["trigger"]), t);
  std::vector<int> everything;
  for (int i = 0; i < static_cast<int>(elements.size()); i++) everything.push_back(i);
  if (!reducer.test("input", everything, everything)) {
    t.note("The program passes on this input: there is no failure to reduce");
    return;
  }
  const std::vector<int> smallest = reducer.ddmin();
  reducer.mark_smallest(smallest);
  t.note("Reduced from " + std::to_string(elements.size()) + " elements to " + std::to_string(smallest.size()) +
         ": the program passes if any one more is removed. That took " + std::to_string(reducer.tests()) + " tests");
}

ALGOVIZ_TOPIC("developer-tools/delta-debugging", run)

}  // namespace
