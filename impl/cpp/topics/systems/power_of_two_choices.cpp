// The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
// ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
// the less loaded one brings the fullest bin down to near the average, almost as well as always taking
// the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
// stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
// random choices spread it.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> kStrategies = {"random", "two choices", "least loaded"};

// The bin with the smallest load; the first such bin on a tie.
int least(const std::vector<int>& loads) {
  int best = 0;
  for (int b = 1; b < static_cast<int>(loads.size()); b++) {
    if (loads[static_cast<std::size_t>(b)] < loads[static_cast<std::size_t>(best)]) best = b;
  }
  return best;
}

void run(const Json& input, Tracer& t) {
  const int bins = static_cast<int>(input["bins"].as_int());
  const int balls = static_cast<int>(input["balls"].as_int());
  const int stale = static_cast<int>(input["stale"].as_int());  // loads are refreshed every `stale` balls; 1 is fresh
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  t.legend("target", "Fullest bin");
  std::vector<std::string> labels;
  for (int b = 0; b < bins; b++) labels.push_back(std::to_string(b));
  std::vector<TracedArray> arrays;
  for (const std::string& name : kStrategies) {
    arrays.push_back(t.labelled_array(name, std::vector<int>(static_cast<std::size_t>(bins), 0), labels));
  }
  TracedPlot chart = t.plot("fullest bin", kStrategies, "balls placed", "balls in the fullest bin", PlotOptions{.steps = kStrategies});
  chart.reference("average at the end", static_cast<double>(balls) / bins);
  const std::size_t count = kStrategies.size();
  std::vector<std::vector<int>> loads(count, std::vector<int>(static_cast<std::size_t>(bins), 0));
  std::vector<std::vector<int>> seen = loads;  // the loads as the dispatcher last saw them
  std::array<int, 3> fullest = {0, 0, 0};
  std::array<int, 3> top = {-1, -1, -1};  // a bin holding that many, marked
  for (const std::string& name : kStrategies) chart.add(name, 0, 0);
  for (int ball = 0; ball < balls; ball++) {
    if (ball % stale == 0) {
      if (ball == stale && stale > 1) {
        t.note("The loads are refreshed. Until now least loaded sent every ball to bin " + std::to_string(least(seen[2])) +
               ": on loads up to " + std::to_string(stale) + " balls old it looked the emptiest every time");
      }
      seen = loads;
    }
    const int first = prng.next_int(bins);
    int second = prng.next_int(bins - 1);
    if (second >= first) second++;  // two different bins
    arrays[1].pointer("first", first);
    arrays[1].pointer("second", second);
    const int other = prng.next_int(bins);
    const std::array<int, 3> chosen = {
        other,
        seen[1][static_cast<std::size_t>(first)] <= seen[1][static_cast<std::size_t>(second)] ? first : second,
        least(seen[2]),
    };
    for (std::size_t s = 0; s < count; s++) {
      const int b = chosen[s];
      int& load = loads[s][static_cast<std::size_t>(b)];
      load++;
      arrays[s].set(b, load);
      if (load > fullest[s]) {
        fullest[s] = load;
        chart.add(kStrategies[s], ball + 1, fullest[s]);
        if (top[s] != b) {
          if (top[s] >= 0) arrays[s].mark(top[s], "idle");
          arrays[s].mark(b, "target");
          top[s] = b;
        }
      }
    }
  }
  arrays[1].pointer("first", -1);
  arrays[1].pointer("second", -1);
  for (std::size_t s = 0; s < count; s++) chart.add(kStrategies[s], balls, fullest[s]);
  t.note(std::to_string(balls) + " balls in " + std::to_string(bins) + " bins. Fullest bin: random " +
         std::to_string(fullest[0]) + ", two choices " + std::to_string(fullest[1]) + ", least loaded " +
         std::to_string(fullest[2]));
}

ALGOVIZ_TOPIC("systems/power-of-two-choices", run)

}  // namespace
