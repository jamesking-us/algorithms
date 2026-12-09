// Weighted interval scheduling: the most valuable set of jobs of which no two overlap.
#include <algorithm>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int FROM = 0, TO = 1, VALUE = 2, BEFORE = 3, BEST = 4;  // the columns of the table

// Jobs are named A, B, C, ... in input order.
std::string name(int k) { return std::string(1, static_cast<char>('A' + k)); }

// Draw the job in table row `row` as a bar from its start to its finish, row 1 at the top.
void draw(TracedPlane& timeline, const std::vector<int>& order, int row, int n, int start, int finish, const std::optional<std::string>& state) {
  const double y = n + 1 - row;
  timeline.path(name(order[row - 1]), {{static_cast<double>(start), y}, {static_cast<double>(finish), y}}, false, state);
}

// Return the indices of a set of jobs of greatest total value of which no two overlap.
// There is at least one job, and every job finishes after it starts. One may start at the
// moment another finishes.
std::vector<int> schedule(const std::vector<int>& starts, const std::vector<int>& finishes,
                          const std::vector<int>& values, Tracer& t) {
  const int n = static_cast<int>(starts.size());
  std::vector<int> order(n);
  std::iota(order.begin(), order.end(), 0);
  // Earliest finish first; ties stay in input order.
  std::stable_sort(order.begin(), order.end(), [&](int i, int j) { return finishes[i] < finishes[j]; });
  std::vector<std::string> names{"none"};
  for (int k : order) {
    names.push_back(name(k));
  }
  TracedGrid jobs = t.table("jobs", names, {"from", "to", "value", "p", "best"});
  const int last = *std::max_element(finishes.begin(), finishes.end());
  TracedPlane timeline = t.plane(
      "timeline", Json(Json::Object{{"x_min", 0}, {"x_max", last}, {"y_min", 0}, {"y_max", n + 1}, {"x_label", "time"}}));
  for (int row = 1; row <= n; row++) {
    const int k = order[row - 1];
    jobs.set(row, FROM, starts[k]);
    jobs.set(row, TO, finishes[k]);
    jobs.set(row, VALUE, values[k]);
    timeline.add(starts[k], n + 1 - row, name(k));
    draw(timeline, order, row, n, starts[k], finishes[k], std::nullopt);
  }
  jobs.set(0, BEST, 0);  // no jobs at all are worth nothing

  for (int j = 1; j <= n; j++) {
    const int start = jobs.get(j, FROM);
    draw(timeline, order, j, n, start, jobs.value(j, TO), "active");
    timeline.path("start", {{static_cast<double>(start), 0.0}, {static_cast<double>(start), static_cast<double>(n + 1)}},
                  false, "pivot");
    // p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
    int p = 0;
    int lo = 1, hi = j - 1;
    while (lo <= hi) {
      const int mid = (lo + hi) / 2;
      if (jobs.get(mid, TO) <= start) {
        p = mid;
        lo = mid + 1;
      } else {
        hi = mid - 1;
      }
    }
    jobs.set(j, BEFORE, p);
    const int value = jobs.get(j, VALUE);
    const int with_j = jobs.get(p, BEST);         // job j, then the best of rows 1..p
    const int without_j = jobs.get(j - 1, BEST);  // the best of rows 1..j-1
    jobs.set(j, BEST, std::max(value + with_j, without_j));
    draw(timeline, order, j, n, start, jobs.value(j, TO), std::nullopt);
  }
  timeline.path("start", {});
  t.set("best", jobs.value(n, BEST));

  // Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
  std::vector<int> chosen;
  int j = n;
  while (j > 0) {
    const int p = jobs.value(j, BEFORE);
    if (jobs.value(j, VALUE) + jobs.value(p, BEST) >= jobs.value(j - 1, BEST)) {
      chosen.push_back(order[j - 1]);
      jobs.mark(j, BEST, "path");
      draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), "path");
      for (int k = j - 1; k > p; k--) {  // rows p+1..j-1 all overlap job j
        jobs.mark(k, BEST, "rejected");
        draw(timeline, order, k, n, jobs.value(k, FROM), jobs.value(k, TO), "rejected");
      }
      j = p;
    } else {
      jobs.mark(j, BEST, "rejected");
      draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), "rejected");
      j--;
    }
  }
  std::reverse(chosen.begin(), chosen.end());
  return chosen;
}

void run(const Json& input, Tracer& t) {
  schedule(input["starts"].as_int_vector(), input["finishes"].as_int_vector(), input["values"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/weighted-interval-scheduling", run)

}  // namespace
