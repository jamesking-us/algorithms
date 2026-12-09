// Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Partitions = std::vector<std::vector<int>>;

// Fill p(m, k), the number of partitions of m into parts no larger than k, for k <= m <= n.
int count_partitions(TracedGrid& p, int n) {
  p.set(0, 0, 1);  // zero has one partition: the empty sum
  for (int m = 1; m <= n; m++) {
    p.set(m, 0, 0);  // a positive number cannot be made from no parts
    for (int k = 1; k <= m; k++) {
      // Either no part is as large as k, or one part is k and the rest is a partition of m - k.
      const int without = p.get(m, k - 1);
      const int rest = m - k;
      const int with_k = p.get(rest, std::min(k, rest));
      p.set(m, k, without + with_k);
    }
  }
  p.mark(n, n, "path");
  return p.value(n, n);
}

// Every way to finish the partition in `picked`: parts summing to `rest`, none larger than `largest`.
void generate(TracedGrid& p, Tracer& t, TracedStack& parts, std::vector<int>& picked, int rest, int largest,
              Partitions& found) {
  t.enter("partitions", {{"rest", rest}, {"largest", largest}});
  p.get(rest, largest);  // how many partitions this call will list
  if (rest == 0) {
    found.push_back(picked);
    t.set("partitions listed", found.size());
    std::string latest;
    for (std::size_t i = 0; i < picked.size(); i++) {
      latest += (i > 0 ? " + " : "") + std::to_string(picked[i]);
    }
    t.set("latest", latest);
  }
  for (int part = largest; part >= 1; part--) {
    // Try the biggest next part first: that gives reverse lexicographic order.
    picked.push_back(part);
    parts.push(part);
    const int remaining = rest - part;
    generate(p, t, parts, picked, remaining, std::min(part, remaining), found);
    picked.pop_back();
    parts.pop();
  }
  t.exit();
}

// Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order.
Partitions integer_partitions(Tracer& t, int n) {
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int m = 0; m <= n; m++) {
    rows.push_back("m=" + std::to_string(m));
    cols.push_back("k=" + std::to_string(m));
  }
  TracedGrid p = t.table("counts", rows, cols);  // counts[m][k] is p(m, k)
  t.legend("path", "p(n): the number of partitions");
  count_partitions(p, n);
  TracedStack parts = t.stack("parts");
  Partitions found;
  std::vector<int> picked;
  generate(p, t, parts, picked, n, n, found);
  return found;
}

void run(const Json& input, Tracer& t) { integer_partitions(t, static_cast<int>(input["n"].as_int())); }

ALGOVIZ_TOPIC("recursion/integer-partitions", run)

}  // namespace
