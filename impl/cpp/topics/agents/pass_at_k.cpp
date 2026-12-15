// pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
// attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
// all of them passed. As k grows the first can only climb and the second can only fall.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A stand-in for running an agent: attempt j at task i passes with probability rates[i] percent.
// Fill the grid, one row per task, and return the outcomes.
std::vector<std::vector<bool>> noisy_attempts(const std::vector<int>& rates, int attempts, Prng& prng,
                                              TracedGrid& grid) {
  std::vector<std::vector<bool>> outcomes;
  for (int task = 0; task < static_cast<int>(rates.size()); task++) {
    std::vector<bool> row;
    for (int attempt = 0; attempt < attempts; attempt++) {
      const bool passed = prng.next_int(100) < rates[static_cast<std::size_t>(task)];
      grid.set(task, attempt, passed ? 1 : 0);
      grid.mark(task, attempt, passed ? "done" : "rejected");
      row.push_back(passed);
    }
    outcomes.push_back(row);
  }
  return outcomes;
}

// For k = 1 .. the number of attempts, count the tasks with at least one pass among their first k
// attempts, and the tasks whose first k attempts all passed. Return the two lists of counts.
std::pair<std::vector<int>, std::vector<int>> pass_curves(TracedGrid& grid, Tracer& t) {
  const int tasks = grid.rows();
  const int attempts = grid.cols();
  std::vector<std::string> columns;
  for (int k = 1; k <= attempts; k++) columns.push_back("k=" + std::to_string(k));
  TracedGrid by_k = t.table("tasks counted", {"pass@k", "pass^k"}, columns);
  TracedPlot chart = t.plot("share of tasks", {"pass@k", "pass^k"}, "k", "share of tasks");
  std::vector<bool> any_passed(static_cast<std::size_t>(tasks), false);  // so far, over attempts 1..k
  std::vector<bool> all_passed(static_cast<std::size_t>(tasks), true);
  std::vector<int> at_least_one;
  std::vector<int> every_time;
  for (int k = 1; k <= attempts; k++) {
    t.set("k", k);
    int some = 0;
    int every = 0;
    for (int task = 0; task < tasks; task++) {
      const std::size_t i = static_cast<std::size_t>(task);
      const bool passed = grid.get(task, k - 1) == 1;
      any_passed[i] = any_passed[i] || passed;
      all_passed[i] = all_passed[i] && passed;
      if (any_passed[i]) some++;
      if (all_passed[i]) every++;
    }
    by_k.set(0, k - 1, some);
    by_k.set(1, k - 1, every);
    chart.add("pass@k", k, static_cast<double>(some) / tasks);
    chart.add("pass^k", k, static_cast<double>(every) / tasks);
    at_least_one.push_back(some);
    every_time.push_back(every);
  }
  return {at_least_one, every_time};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Pass");
  t.legend("rejected", "Fail");
  const std::vector<int> rates = input["rates"].as_int_vector();
  const int attempts = static_cast<int>(input["attempts"].as_int());
  const int tasks = static_cast<int>(rates.size());
  std::vector<std::string> rows;
  std::vector<std::string> columns;
  for (int i = 0; i < tasks; i++) rows.push_back("task " + std::to_string(i + 1));
  for (int j = 0; j < attempts; j++) columns.push_back(std::to_string(j + 1));
  TracedGrid grid = t.table("attempts", rows, columns);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  noisy_attempts(rates, attempts, prng, grid);
  const auto [at_least_one, every_time] = pass_curves(grid, t);
  t.note("With one attempt " + std::to_string(at_least_one.front()) + " of " + std::to_string(tasks) +
         " tasks pass. With " + std::to_string(attempts) + " attempts, " + std::to_string(at_least_one.back()) +
         " pass at least once (pass@" + std::to_string(attempts) + ") and " + std::to_string(every_time.back()) +
         " pass every time (pass^" + std::to_string(attempts) + ")");
}

ALGOVIZ_TOPIC("agents/pass-at-k", run)

}  // namespace
