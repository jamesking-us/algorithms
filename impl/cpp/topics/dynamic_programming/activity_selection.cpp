// Activity selection: fit the most activities into one room by always taking the one that finishes first.
#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int START = 0, FINISH = 1;  // the columns of the table

// Activities are named A, B, C, ... in input order.
std::string name(int k) { return std::string(1, static_cast<char>('A' + k)); }

// Return the indices of a largest set of activities of which no two overlap.
// Every activity finishes after it starts. One may start at the moment another finishes.
std::vector<int> select_activities(const std::vector<int>& starts, const std::vector<int>& finishes, Tracer& t) {
  const int n = static_cast<int>(starts.size());
  std::vector<int> order(n);
  std::iota(order.begin(), order.end(), 0);
  // Earliest finish first; ties stay in input order.
  std::stable_sort(order.begin(), order.end(), [&](int i, int j) { return finishes[i] < finishes[j]; });
  std::vector<std::string> names;
  for (int k : order) {
    names.push_back(name(k));
  }
  TracedGrid table = t.table("activities", names, {"from", "to"});
  for (int row = 0; row < n; row++) {
    table.set(row, START, starts[order[row]]);
    table.set(row, FINISH, finishes[order[row]]);
  }

  std::vector<int> chosen;
  int free_from = 0;  // when the last chosen activity finishes
  for (int row = 0; row < n; row++) {
    const int start = table.get(row, START);
    if (chosen.empty() || start >= free_from) {
      chosen.push_back(order[row]);
      free_from = table.get(row, FINISH);
      t.set("free from", free_from);
      table.mark(row, START, "path");
      table.mark(row, FINISH, "path");
    } else {
      table.mark(row, START, "rejected");  // it starts before the room is free
      table.mark(row, FINISH, "rejected");
    }
  }
  t.set("chosen", chosen.size());
  return chosen;
}

void run(const Json& input, Tracer& t) {
  select_activities(input["starts"].as_int_vector(), input["finishes"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/activity-selection", run)

}  // namespace
