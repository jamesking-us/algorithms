// Dynamic time warping: how alike two series are when either may run faster or slower in places.
#include <algorithm>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Match every sample of a with one or more samples of b, and the other way round, keeping both
// in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
// Return the matched pairs (i, j) from first to last. Both series have at least one sample.
std::vector<std::pair<int, int>> dynamic_time_warping(const std::vector<int>& a, const std::vector<int>& b, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  // Draw a above b: x is the time, y the value, and a is lifted clear of b.
  const int high = std::max(*std::max_element(a.begin(), a.end()), *std::max_element(b.begin(), b.end()));
  const int lift = high + 2;
  TracedPlane series = t.plane("series", Json(Json::Object{{"x_min", 0},
                                                           {"x_max", std::max({n, m, 2}) - 1},
                                                           {"y_min", 0},
                                                           {"y_max", lift + high + 1},
                                                           {"x_label", "time"}}));
  std::vector<std::pair<double, double>> line;
  for (int i = 0; i < n; i++) {
    series.add(i, a[i] + lift, i == 0 ? std::optional<std::string>("a") : std::nullopt);
    line.emplace_back(i, a[i] + lift);
  }
  series.path("a", line);
  line.clear();
  for (int j = 0; j < m; j++) {
    series.add(j, b[j], j == 0 ? std::optional<std::string>("b") : std::nullopt);
    line.emplace_back(j, b[j]);
  }
  series.path("b", line);

  // cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
  std::vector<std::string> row_labels;
  for (int v : a) {
    row_labels.push_back(std::to_string(v));
  }
  std::vector<std::string> col_labels;
  for (int v : b) {
    col_labels.push_back(std::to_string(v));
  }
  TracedGrid cost = t.table("cost", row_labels, col_labels);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < m; j++) {
      const int apart = std::abs(a[i] - b[j]);
      if (i == 0 && j == 0) {
        cost.set(i, j, apart);
      } else if (i == 0) {
        const int left = cost.get(i, j - 1);  // b runs on while a waits at its first sample
        cost.set(i, j, apart + left);
      } else if (j == 0) {
        const int above = cost.get(i - 1, j);
        cost.set(i, j, apart + above);
      } else {
        const int diagonal = cost.get(i - 1, j - 1);  // both move on
        const int above = cost.get(i - 1, j);         // a moves on, b waits
        const int left = cost.get(i, j - 1);          // b moves on, a waits
        cost.set(i, j, apart + std::min({diagonal, above, left}));
      }
    }
  }
  t.set("distance", cost.value(n - 1, m - 1));

  // Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
  std::vector<std::pair<int, int>> pairs;
  int i = n - 1;
  int j = m - 1;
  while (true) {
    cost.mark(i, j, "path");
    series.path("a" + std::to_string(i) + "-b" + std::to_string(j),
                {{static_cast<double>(i), static_cast<double>(a[i] + lift)},
                 {static_cast<double>(j), static_cast<double>(b[j])}},
                false, "path");
    pairs.emplace_back(i, j);
    if (i == 0 && j == 0) {
      break;
    }
    if (i == 0) {
      j--;
    } else if (j == 0) {
      i--;
    } else {
      const int diagonal = cost.value(i - 1, j - 1);
      const int above = cost.value(i - 1, j);
      const int left = cost.value(i, j - 1);
      if (diagonal <= above && diagonal <= left) {
        i--;
        j--;
      } else if (above <= left) {
        i--;
      } else {
        j--;
      }
    }
  }
  std::reverse(pairs.begin(), pairs.end());
  return pairs;
}

void run(const Json& input, Tracer& t) {
  dynamic_time_warping(input["a"].as_int_vector(), input["b"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/dynamic-time-warping", run)

}  // namespace
