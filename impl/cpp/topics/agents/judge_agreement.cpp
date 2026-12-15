// Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
// the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
// agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these
// pass rates would reach by chance.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int HUMAN = 0;  // the rows of the table of labels
constexpr int JUDGE = 1;
constexpr int PASS = 0;  // rows and columns of the confusion matrix
constexpr int FAIL = 1;

using Counts = std::array<std::array<int, 2>, 2>;

struct Agreement {
  double observed;
  double expected;
  double kappa;
};

// A stand-in for a model judging each item: it gives the human's label, except that it turns a pass into
// a fail with probability pass_to_fail percent and a fail into a pass with fail_to_pass percent.
std::vector<int> biased_judge(const std::vector<int>& human, int pass_to_fail, int fail_to_pass, Prng& prng) {
  std::vector<int> judge;
  for (const int label : human) {
    const bool flip = prng.next_int(100) < (label == 1 ? pass_to_fail : fail_to_pass);
    judge.push_back(flip ? 1 - label : label);
  }
  return judge;
}

// Count the items by (human label, judge label). Rows are the human's label, columns the judge's.
Counts confusion(TracedGrid& labels, TracedGrid& matrix) {
  Counts counts = {{{0, 0}, {0, 0}}};
  for (int item = 0; item < labels.cols(); item++) {
    const int human = labels.get(HUMAN, item) == 1 ? PASS : FAIL;
    const int judge = labels.get(JUDGE, item) == 1 ? PASS : FAIL;
    const std::size_t h = static_cast<std::size_t>(human);
    const std::size_t j = static_cast<std::size_t>(judge);
    counts[h][j]++;
    matrix.set(human, judge, counts[h][j]);
  }
  return counts;
}

// Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both labellers
// always give the same single label, where the formula would divide by zero.
Agreement agreement(const Counts& counts) {
  const int n = counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1];
  const int agree = counts[0][0] + counts[1][1];
  const int human_pass = counts[0][0] + counts[0][1];
  const int judge_pass = counts[0][0] + counts[1][0];
  // By chance both say pass with probability (human_pass / n) * (judge_pass / n), and likewise for fail.
  const int chance = human_pass * judge_pass + (n - human_pass) * (n - judge_pass);  // times n * n
  const double observed = static_cast<double>(agree) / n;
  const double expected = static_cast<double>(chance) / (n * n);
  if (chance == n * n) return {observed, expected, 0.0};
  return {observed, expected, static_cast<double>(agree * n - chance) / (n * n - chance)};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Agree");
  t.legend("rejected", "Disagree");
  const std::vector<int> human = input["human"].as_int_vector();
  std::vector<int> judge;
  if (input.contains("judge")) {
    judge = input["judge"].as_int_vector();
  } else {
    Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
    judge = biased_judge(human, static_cast<int>(input["pass_to_fail"].as_int()),
                         static_cast<int>(input["fail_to_pass"].as_int()), prng);
  }
  const int n = static_cast<int>(human.size());
  std::vector<std::string> columns;
  for (int i = 0; i < n; i++) columns.push_back(std::to_string(i + 1));
  TracedGrid labels = t.table("labels", {"human", "judge"}, columns);
  for (int item = 0; item < n; item++) {
    const std::size_t i = static_cast<std::size_t>(item);
    labels.set(HUMAN, item, human[i]);
    labels.set(JUDGE, item, judge[i]);
    labels.mark(JUDGE, item, judge[i] == human[i] ? "done" : "rejected");
  }
  TracedGrid matrix = t.table("confusion matrix", {"human: pass", "human: fail"}, {"judge: pass", "judge: fail"});
  for (int row = 0; row < 2; row++) {
    for (int column = 0; column < 2; column++) {
      matrix.set(row, column, 0);
      matrix.mark(row, column, row == column ? "done" : "rejected");
    }
  }
  const Counts counts = confusion(labels, matrix);
  const Agreement result = agreement(counts);
  t.set("raw agreement", result.observed);
  t.set("agreement by chance", result.expected);
  t.set("kappa", result.kappa);
  const int agree = counts[PASS][PASS] + counts[FAIL][FAIL];
  t.note("The judge agrees with the human on " + std::to_string(agree) + " of " + std::to_string(n) +
         " items. Labellers who pass " + std::to_string(counts[PASS][PASS] + counts[PASS][FAIL]) + " and " +
         std::to_string(counts[PASS][PASS] + counts[FAIL][PASS]) + " of " + std::to_string(n) +
         " would agree on about " + std::to_string(static_cast<int>(result.expected * n + 0.5)) +
         " by chance alone");
  if (counts[FAIL][PASS] > counts[PASS][FAIL] &&
      counts[FAIL][PASS] * 2 >= counts[FAIL][PASS] + counts[FAIL][FAIL]) {
    t.note("The judge is lenient: it passes " + std::to_string(counts[FAIL][PASS]) + " of the " +
           std::to_string(counts[FAIL][PASS] + counts[FAIL][FAIL]) + " items the human failed");
  }
}

ALGOVIZ_TOPIC("agents/judge-agreement", run)

}  // namespace
