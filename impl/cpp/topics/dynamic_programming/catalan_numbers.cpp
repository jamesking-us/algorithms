// Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Every sequence of matching brackets with this many pairs, written as "(" inside ")" after.
// They come grouped by how many pairs the first bracket encloses, as in the recurrence.
std::vector<std::string> bracket_sequences(int pairs) {
  if (pairs == 0) {
    return {""};
  }
  std::vector<std::string> found;
  for (int inside = 0; inside < pairs; inside++) {
    for (const std::string& a : bracket_sequences(inside)) {
      for (const std::string& b : bracket_sequences(pairs - 1 - inside)) {
        found.push_back("(" + a + ")" + b);
      }
    }
  }
  return found;
}

// Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs.
int catalan(int n, int listed, Tracer& t) {
  std::vector<std::string> sizes;
  for (int m = 0; m <= n; m++) {
    sizes.push_back(std::to_string(m));
  }
  TracedGrid numbers = t.table("catalan", {"C"}, sizes);  // catalan[m]: C(m)
  std::vector<std::string> pair_labels;
  for (int m = 1; m <= n; m++) {
    pair_labels.push_back(m == 1 ? "1 pair" : std::to_string(m) + " pairs");
  }
  std::vector<std::string> inside_labels(sizes.begin(), sizes.end() - 1);
  TracedGrid terms = t.table("terms", pair_labels, inside_labels);
  // terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
  numbers.set(0, 0, 1);  // one sequence with no brackets: the empty one

  for (int m = 1; m <= n; m++) {
    int total = 0;
    for (int i = 0; i < m; i++) {
      int inside = numbers.get(0, i);         // what the first bracket encloses
      int after = numbers.get(0, m - 1 - i);  // what follows it
      terms.set(m - 1, i, inside * after);
      total += inside * after;
    }
    numbers.set(0, m, total);
  }
  t.set("C(" + std::to_string(n) + ")", numbers.value(0, n));

  // Write out the sequences of `listed` pairs, one group of the recurrence at a time.
  for (int pairs_inside = 0; pairs_inside < listed; pairs_inside++) {
    int pairs_after = listed - 1 - pairs_inside;
    std::string shape = "(" + std::to_string(pairs_inside) + ")" + std::to_string(pairs_after);
    TracedText group = t.text(shape, "");  // named after its shape: ( inside ) after
    terms.mark(listed - 1, pairs_inside, "active");
    for (const std::string& a : bracket_sequences(pairs_inside)) {
      for (const std::string& b : bracket_sequences(pairs_after)) {
        std::string separator = group.size() == 0 ? "" : " ";
        group.append(separator + "(" + a + ")" + b);
      }
    }
    terms.mark(listed - 1, pairs_inside, "done");
  }
  return numbers.value(0, n);
}

void run(const Json& input, Tracer& t) {
  catalan(static_cast<int>(input["n"].as_int()), static_cast<int>(input["list"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/catalan-numbers", run)

}  // namespace
