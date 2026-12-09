// Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Results = std::vector<std::vector<int>>;

// The values in `picked` are chosen. Choose the rest from positions start and later.
void choose(TracedArray& a, Tracer& t, TracedStack& chosen, int k, int start, std::vector<int>& picked,
            Results& found) {
  const int need = k - static_cast<int>(picked.size());
  t.enter("choose", {{"start", start}, {"need", need}});
  if (need == 0) {
    found.push_back(picked);  // k values chosen: one combination
    t.set("combinations", found.size());
    std::string latest;
    for (std::size_t p = 0; p < picked.size(); p++) {
      latest += (p > 0 ? ", " : "") + std::to_string(picked[p]);
    }
    t.set("latest", latest);
    t.exit();
    return;
  }
  const int n = a.size();
  a.range("candidates", start, n - 1);
  for (int i = start; i < n; i++) {
    if (n - i < need) {
      // Prune: fewer values are left than are still needed, so no choice from here can succeed.
      a.range("too few left", i, n - 1);
      a.range("too few left", 0, -1);
      break;
    }
    const int value = a.get(i);
    picked.push_back(value);
    chosen.push(value);
    a.mark(i, "path");
    choose(a, t, chosen, k, i + 1, picked, found);
    a.range("candidates", start, n - 1);
    picked.pop_back();  // undo the choice, so the next value takes its place
    chosen.pop();
    a.mark(i, "idle");
  }
  t.exit();
}

// Return every k-element subset of the values, each in the order the values appear.
Results combinations(TracedArray& a, Tracer& t, int k) {
  TracedStack chosen = t.stack("chosen");
  Results found;
  std::vector<int> picked;
  choose(a, t, chosen, k, 0, picked, found);
  a.range("candidates", 0, -1);
  return found;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("values", input["values"]);
  t.legend("path", "Chosen");
  combinations(a, t, static_cast<int>(input["k"].as_int()));
}

ALGOVIZ_TOPIC("recursion/combinations", run)

}  // namespace
