// Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.
#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int DEADLINE = 0, PROFIT = 1, SLOT = 2;  // the columns of the jobs table

// Jobs are named A, B, C, ... in input order.
std::string name(int k) { return std::string(1, static_cast<char>('A' + k)); }

// Each job takes one unit of time and earns its profit if it is done by its deadline.
// Return the job done in each time slot 1, 2, ... (by input index), or -1 for an idle slot.
//
// There is at least one job, every deadline is at least 1, and every profit is positive.
std::vector<int> sequence(const std::vector<int>& deadlines, const std::vector<int>& profits, Tracer& t) {
  const int n = static_cast<int>(deadlines.size());
  std::vector<int> order(n);
  std::iota(order.begin(), order.end(), 0);
  // Most profitable first; ties stay in input order.
  std::stable_sort(order.begin(), order.end(), [&](int i, int j) { return profits[i] > profits[j]; });
  std::vector<std::string> names;
  for (int k : order) {
    names.push_back(name(k));
  }
  TracedGrid jobs = t.table("jobs", names, {"deadline", "profit", "slot"});
  for (int row = 0; row < n; row++) {
    jobs.set(row, DEADLINE, deadlines[order[row]]);
    jobs.set(row, PROFIT, profits[order[row]]);
  }
  const int last = *std::max_element(deadlines.begin(), deadlines.end());
  std::vector<std::string> slot_names;
  for (int s = 1; s <= last; s++) {
    slot_names.push_back(std::to_string(s));
  }
  TracedGrid slots = t.table("slots", {"profit"}, slot_names);  // an empty slot reads 0

  std::vector<int> done_in(last, -1);
  int total = 0;
  for (int row = 0; row < n; row++) {
    const int deadline = jobs.get(row, DEADLINE);
    const int profit = jobs.get(row, PROFIT);
    // The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
    int slot = deadline;
    while (slot >= 1 && slots.get(0, slot - 1) != 0) {
      slot--;
    }
    if (slot >= 1) {
      slots.set(0, slot - 1, profit);
      jobs.set(row, SLOT, slot);
      jobs.mark(row, PROFIT, "path");
      done_in[slot - 1] = order[row];
      total += profit;
      t.set("profit", total);
    } else {
      jobs.mark(row, PROFIT, "rejected");  // every slot up to its deadline is taken
    }
  }
  return done_in;
}

void run(const Json& input, Tracer& t) {
  sequence(input["deadlines"].as_int_vector(), input["profits"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/job-sequencing", run)

}  // namespace
