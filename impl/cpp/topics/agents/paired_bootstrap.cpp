// Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
// To see how far that difference could be an accident of which tasks were in the set, draw a new set of
// the same size from the tasks, with replacement, many times, and recompute the difference each time. The
// spread of those differences gives a confidence interval, and the share of resamples in which the first
// system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
// system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
// a stated rule from the shared Prng.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BINS = 17;             // bars of the histogram
const int TASKS = 0, DRAWN = 1;  // the columns of the outcomes table
const int DETAILED = 4;          // resamples shown one at a time

using Counts = std::array<int, 4>;

struct Outcomes {
  std::vector<int> a;  // 1 where the first system passed the task, else 0
  std::vector<int> b;
};

// Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a system passes
// it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both systems meet
// the same difficulty, which is what makes their outcomes go together.
Outcomes make_outcomes(int tasks, int skill_a, int skill_b, int luck, Prng& prng) {
  Outcomes made;
  for (int task = 0; task < tasks; task++) {
    const int difficulty = prng.next_int(100);
    const int luck_a = prng.next_int(2 * luck + 1) - luck;
    const int luck_b = prng.next_int(2 * luck + 1) - luck;
    made.a.push_back(skill_a + luck_a > difficulty ? 1 : 0);
    made.b.push_back(skill_b + luck_b > difficulty ? 1 : 0);
  }
  return made;
}

// The four numbers the table shows. Paired, the tasks sorted by what the two systems did: both passed,
// only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B passed, B failed.
Counts count_outcomes(const std::vector<int>& a, const std::vector<int>& b, bool paired) {
  Counts counts = {0, 0, 0, 0};
  for (std::size_t i = 0; i < a.size(); i++) {
    if (paired) {
      counts[static_cast<std::size_t>(2 * (1 - a[i]) + (1 - b[i]))]++;
    } else {
      counts[static_cast<std::size_t>(1 - a[i])]++;
      counts[static_cast<std::size_t>(3 - b[i])]++;
    }
  }
  return counts;
}

// Draw as many tasks as there are, with replacement, and count the outcomes among the draws, in the
// order of `count_outcomes`. Paired, both systems are scored on the same draws; unpaired, each gets
// draws of its own.
Counts resample(const std::vector<int>& a, const std::vector<int>& b, bool paired, Prng& prng) {
  const int n = static_cast<int>(a.size());
  Counts drawn = {0, 0, 0, 0};
  for (int draw = 0; draw < n; draw++) {
    const std::size_t i = static_cast<std::size_t>(prng.next_int(n));
    if (paired) {
      drawn[static_cast<std::size_t>(2 * (1 - a[i]) + (1 - b[i]))]++;
    } else {
      const std::size_t j = static_cast<std::size_t>(prng.next_int(n));
      drawn[static_cast<std::size_t>(1 - a[i])]++;
      drawn[static_cast<std::size_t>(3 - b[j])]++;
    }
  }
  return drawn;
}

// A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A" minus
// "only B".
int difference(const Counts& counts, bool paired) { return paired ? counts[1] - counts[2] : counts[0] - counts[2]; }

// The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
// Differences beyond the ends go in the end bars.
int bin_of(int value, int low, int width) {
  if (value < low) return 0;
  return std::min((value - low) / width, BINS - 1);
}

struct Spread {
  int lower;  // the bounds of the middle 95% of the differences
  int upper;
  int ahead;  // resamples in which A was ahead
  int level;  // resamples in which the two were level
};

// Resample `resamples` times and summarise the differences.
Spread bootstrap(const std::vector<int>& a, const std::vector<int>& b, bool paired, int resamples, int low, int width,
                 Prng& prng, TracedArray& bars, TracedGrid& outcomes, Tracer& t) {
  const int n = static_cast<int>(a.size());
  std::vector<int> tally(static_cast<std::size_t>(2 * n + 1), 0);  // tally[d + n] counts the resamples with difference d
  std::vector<int> heights(BINS, 0);
  const int batch = std::max(resamples / 10, 1);
  for (int r = 0; r < resamples; r++) {
    const Counts drawn = resample(a, b, paired, prng);
    const int d = difference(drawn, paired);
    tally[static_cast<std::size_t>(d + n)]++;
    heights[static_cast<std::size_t>(bin_of(d, low, width))]++;
    if (r < DETAILED) {  // the first few, in full
      for (int row = 0; row < 4; row++) outcomes.set(row, DRAWN, drawn[static_cast<std::size_t>(row)]);
      t.set("difference in this resample", d);
    }
    if (r < DETAILED || (r + 1) % batch == 0 || r + 1 == resamples) {
      t.set("resamples", r + 1);
      for (int k = 0; k < BINS; k++) {
        if (heights[static_cast<std::size_t>(k)] != bars.peek(k)) bars.set(k, heights[static_cast<std::size_t>(k)]);
      }
    }
  }
  // The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
  const int skip = resamples * 25 / 1000;
  int lower = -n;
  int below = tally[0];
  while (below <= skip) {
    lower++;
    below += tally[static_cast<std::size_t>(lower + n)];
  }
  int upper = n;
  int above = tally[static_cast<std::size_t>(2 * n)];
  while (above <= skip) {
    upper--;
    above += tally[static_cast<std::size_t>(upper + n)];
  }
  int ahead = 0;
  for (int d = 1; d <= n; d++) ahead += tally[static_cast<std::size_t>(d + n)];
  return {lower, upper, ahead, tally[static_cast<std::size_t>(n)]};
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Counts towards the difference");
  t.legend("pivot", "No difference");
  const int n = static_cast<int>(input["tasks"].as_int());
  const bool paired = input["paired"].as_bool();
  const int resamples = static_cast<int>(input["resamples"].as_int());
  const int low = static_cast<int>(input["low"].as_int());
  const int width = static_cast<int>(input["bin"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Outcomes made = make_outcomes(n, static_cast<int>(input["skill_a"].as_int()),
                                      static_cast<int>(input["skill_b"].as_int()),
                                      static_cast<int>(input["luck"].as_int()), prng);
  const std::vector<std::string> rows = paired
                                            ? std::vector<std::string>{"both pass", "only A", "only B", "both fail"}
                                            : std::vector<std::string>{"A passes", "A fails", "B passes", "B fails"};
  TracedGrid outcomes = t.table("outcomes", rows, {"tasks", "drawn"});
  const Counts counts = count_outcomes(made.a, made.b, paired);
  for (int row = 0; row < 4; row++) outcomes.set(row, TASKS, counts[static_cast<std::size_t>(row)]);
  outcomes.mark(paired ? 1 : 0, TASKS, "active");
  outcomes.mark(2, TASKS, "active");
  const int observed = difference(counts, paired);
  t.set("observed difference", observed);
  TracedArray bars = t.array("differences", std::vector<int>(BINS, 0));
  bars.mark(bin_of(0, low, width), "pivot");
  t.note("Each bar counts the resamples whose difference falls in a range " + std::to_string(width) +
         (width == 1 ? " task" : " tasks") + " wide. Bar 0 starts at " + std::to_string(low) +
         ", and the marked bar holds a difference of zero");
  const Spread spread = bootstrap(made.a, made.b, paired, resamples, low, width, prng, bars, outcomes, t);
  bars.range("95%", bin_of(spread.lower, low, width), bin_of(spread.upper, low, width));
  t.set("interval", std::to_string(spread.lower) + " to " + std::to_string(spread.upper));
  t.set("A ahead", spread.ahead);
  const int passes_a = paired ? counts[0] + counts[1] : counts[0];
  const int passes_b = paired ? counts[0] + counts[2] : counts[2];
  const std::string verdict =
      spread.lower <= 0 && 0 <= spread.upper
          ? "the interval includes 0, so this eval cannot tell the two apart"
          : "the interval excludes 0, so the difference is unlikely to be an accident of the task set";
  t.note("A passes " + std::to_string(passes_a) + " of " + std::to_string(n) + " tasks and B " +
         std::to_string(passes_b) + ": " + std::to_string(observed) + " apart. In " + std::to_string(spread.ahead) +
         " of " + std::to_string(resamples) + (paired ? " paired" : " unpaired") + " resamples A is ahead (" +
         std::to_string(spread.level) + " level), and 95% of the differences lie from " + std::to_string(spread.lower) +
         " to " + std::to_string(spread.upper) + " tasks: " + verdict);
}

ALGOVIZ_TOPIC("agents/paired-bootstrap", run)

}  // namespace
