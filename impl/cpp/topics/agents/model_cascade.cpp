// Model routing by cascade: every request goes to a cheap model first, which answers and says how
// confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
// answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
// depends on whether the cheap model's confidence can be trusted.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int DIFFICULTY = 0;  // the rows of the table of requests
constexpr int CONFIDENCE = 1;
constexpr int CHEAP_RIGHT = 2;
constexpr int COSTLY_RIGHT = 3;
constexpr int ESCALATED = 0;  // the columns of the sweep
constexpr int COST = 1;
constexpr int CORRECT = 2;

struct Result {
  int escalated;
  int cost;
  int correct;
};

// Stand-ins for the two models. The cheap one is right with probability (100 - difficulty) percent; its
// confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has nothing
// to do with the difficulty if it is overconfident. The costly one is right costly_accuracy percent of the
// time whatever the difficulty.
void stand_in_models(const std::vector<int>& difficulties, bool overconfident, int costly_accuracy, Prng& prng,
                     TracedGrid& requests) {
  for (int r = 0; r < static_cast<int>(difficulties.size()); r++) {
    const int difficulty = difficulties[static_cast<std::size_t>(r)];
    const bool cheap_right = prng.next_int(100) >= difficulty;
    const int noise = prng.next_int(21);
    int confidence = overconfident ? 75 + noise : 100 - difficulty + noise - 10;
    if (confidence > 99) confidence = 99;
    if (confidence < 0) confidence = 0;
    const bool costly_right = prng.next_int(100) < costly_accuracy;
    requests.set(DIFFICULTY, r, difficulty);
    requests.set(CONFIDENCE, r, confidence);
    requests.set(CHEAP_RIGHT, r, cheap_right ? 1 : 0);
    requests.set(COSTLY_RIGHT, r, costly_right ? 1 : 0);
  }
}

// Route every request at one threshold. Return how many escalated, the total cost and the number of
// correct answers.
Result cascade(TracedGrid& requests, int threshold, int cheap_cost, int costly_cost) {
  int escalated = 0;
  int cost = 0;
  int correct = 0;
  for (int r = 0; r < requests.cols(); r++) {
    cost += cheap_cost;  // the cheap model always runs
    if (requests.value(CONFIDENCE, r) < threshold) {
      escalated++;
      cost += costly_cost;
      correct += requests.value(COSTLY_RIGHT, r);
      requests.mark(CONFIDENCE, r, "frontier");
    } else {
      correct += requests.value(CHEAP_RIGHT, r);
    }
  }
  return {escalated, cost, correct};
}

// Run the cascade at each threshold in turn, lowest first, and chart cost against accuracy.
std::vector<Result> sweep(TracedGrid& requests, const std::vector<int>& thresholds, int cheap_cost,
                          int costly_cost, TracedGrid& table, TracedPlot& chart, Tracer& t) {
  std::vector<Result> results;
  const int n = requests.cols();
  for (const int threshold : thresholds) {
    t.set("threshold", threshold);
    const Result result = cascade(requests, threshold, cheap_cost, costly_cost);
    const int row = table.add_row("below " + std::to_string(threshold));
    table.set(row, ESCALATED, result.escalated);
    table.set(row, COST, result.cost);
    table.set(row, CORRECT, result.correct);
    chart.add("cascade", result.cost, static_cast<double>(result.correct) / n);
    results.push_back(result);
  }
  return results;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Escalated");
  t.legend("done", "Chosen threshold");
  const std::vector<int> difficulties = input["difficulties"].as_int_vector();
  const std::vector<int> thresholds = input["thresholds"].as_int_vector();
  const int n = static_cast<int>(difficulties.size());
  std::vector<std::string> columns;
  for (int r = 0; r < n; r++) columns.push_back(std::to_string(r + 1));
  TracedGrid requests = t.table("requests", {"difficulty", "confidence", "cheap right", "costly right"}, columns);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  stand_in_models(difficulties, input["overconfident"].as_bool(), static_cast<int>(input["costly_accuracy"].as_int()),
                  prng, requests);
  TracedGrid table = t.table("sweep", std::vector<std::string>{}, {"escalated", "cost", "correct"});
  TracedPlot chart =
      t.plot("cost against accuracy", {"cascade", "straight line"}, "total cost (cents)", "share correct");
  const std::vector<Result> results =
      sweep(requests, thresholds, static_cast<int>(input["cheap_cost"].as_int()),
            static_cast<int>(input["costly_cost"].as_int()), table, chart, t);
  // The straight line between the two ends is what escalating requests at random would give.
  const Result first = results.front();
  const Result last = results.back();
  chart.add("straight line", first.cost, static_cast<double>(first.correct) / n);
  chart.add("straight line", last.cost, static_cast<double>(last.correct) / n);
  int best = 0;  // the cheapest threshold whose accuracy is within one answer of the best
  int most = 0;
  for (const Result& result : results) {
    if (result.correct > most) most = result.correct;
  }
  while (results[static_cast<std::size_t>(best)].correct < most - 1) best++;
  table.mark(best, CORRECT, "done");
  const std::string everything = "Escalating everything costs " + std::to_string(last.cost) + " cents for " +
                                 std::to_string(last.correct) + " of " + std::to_string(n) + " correct. ";
  if (best == static_cast<int>(results.size()) - 1) {
    t.note(everything + "No lower threshold comes within one answer of that: this confidence does not pick out "
                        "the requests that need the costly model");
  } else {
    const Result& chosen = results[static_cast<std::size_t>(best)];
    t.note(everything + "Escalating only below " + std::to_string(thresholds[static_cast<std::size_t>(best)]) +
           " costs " + std::to_string(chosen.cost) + " cents for " + std::to_string(chosen.correct) + " correct");
  }
}

ALGOVIZ_TOPIC("agents/model-cascade", run)

}  // namespace
