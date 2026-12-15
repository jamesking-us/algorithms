// Parallelization, two ways. Voting: ask the same question several times and keep the most common
// answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
// split a job into independent parts, give each to its own worker, and join the results. The model is a
// stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The stand-in for one model call: the right answer `truth` p times in 100, otherwise one of the other
// answers, chosen in proportion to weights (one weight per wrong answer, in order).
int noisy_answer(Prng& prng, int truth, int p, const std::vector<int>& weights) {
  if (prng.next_int(100) < p) return truth;
  int total = 0;
  for (int weight : weights) total += weight;
  int pick = prng.next_int(total);
  int k = 0;
  while (pick >= weights[k]) {
    pick -= weights[k];
    k++;
  }
  return k < truth ? k : k + 1;  // the k-th answer that is not the right one
}

// The answer given most often. Among equals, the one that was given first.
int plurality(const std::vector<int>& answers, int options) {
  std::vector<int> count(options, 0);
  for (int answer : answers) count[answer]++;
  int best = 0;
  for (int c : count) best = std::max(best, c);
  for (int answer : answers) {
    if (count[answer] == best) return answer;
  }
  return -1;  // no answers at all
}

// Ask the question n times, tally the answers as they arrive, and return the winner.
int vote(TracedArray& tally, TracedList& samples, Prng& prng, int n, int truth, int p, const std::vector<int>& weights) {
  tally.mark(truth, "target");
  std::vector<int> answers;
  for (int i = 0; i < n; i++) {
    const int answer = noisy_answer(prng, truth, p, weights);
    answers.push_back(answer);
    samples.append(answer);
    tally.set(answer, tally.peek(answer) + 1);
  }
  const int winner = plurality(answers, tally.size());
  tally.mark(winner, winner == truth ? "done" : "rejected");
  return winner;
}

// How many of `trials` separate votes of n answers each come out right.
int measure(Prng& prng, int n, int trials, int options, int truth, int p, const std::vector<int>& weights) {
  int right = 0;
  std::vector<int> answers(n);
  for (int trial = 0; trial < trials; trial++) {
    for (int i = 0; i < n; i++) answers[i] = noisy_answer(prng, truth, p, weights);
    if (plurality(answers, options) == truth) right++;
  }
  return right;
}

// Measure the vote's accuracy for every p in `ps` and every number of votes in `sizes`, and chart it in
// percent. Return the counts of right outcomes, by p and then by size.
std::vector<std::vector<int>> accuracy_chart(TracedPlot& chart, Prng& prng, const std::vector<int>& sizes, int trials,
                                             int options, int truth, const std::vector<int>& ps,
                                             const std::vector<int>& weights) {
  std::vector<std::vector<int>> counts;
  for (int p : ps) {
    std::vector<int> row;
    for (int n : sizes) {
      const int right = measure(prng, n, trials, options, truth, p, weights);
      chart.add("p = " + std::to_string(p) + "%", n, 100.0 * right / trials);
      row.push_back(right);
    }
    counts.push_back(row);
  }
  return counts;
}

// Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let one
// worker total each run, and join the totals. A worker's time is the size of its part. Return the joined
// total and the time taken when the workers run side by side.
std::pair<int, int> section(TracedArray& job, TracedArray& results, Tracer& t) {
  const int n = job.size();
  const int workers = results.size();
  int longest = 0;
  for (int w = 0; w < workers; w++) {
    const int lo = w * n / workers;
    const int hi = (w + 1) * n / workers - 1;
    job.range("part", lo, hi);
    int subtotal = 0;
    for (int i = lo; i <= hi; i++) subtotal += job.get(i);
    results.set(w, subtotal);
    longest = std::max(longest, subtotal);
  }
  job.range("part", 0, -1);
  int total = 0;
  for (int w = 0; w < workers; w++) total += results.get(w);  // the join
  t.set("joined result", total);
  t.set("time in parallel", longest);
  return {total, longest};
}

void run(const Json& input, Tracer& t) {
  if (input.contains("items")) {
    const int workers = static_cast<int>(input["workers"].as_int());
    TracedArray job = t.array("job", input["items"]);
    TracedArray results = t.array("results", std::vector<int>(workers, 0));
    const std::pair<int, int> joined = section(job, results, t);
    t.note("One worker doing every part in turn would take " + std::to_string(joined.first) + " units of time; " +
           std::to_string(workers) + " side by side take as long as the largest part, " + std::to_string(joined.second));
    return;
  }
  t.legend("target", "Right answer");
  t.legend("done", "Winner, right");
  t.legend("rejected", "Winner, wrong");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int options = static_cast<int>(input["options"].as_int());
  const int truth = static_cast<int>(input["truth"].as_int());
  const int samples_wanted = static_cast<int>(input["samples"].as_int());
  const int trials = static_cast<int>(input["trials"].as_int());
  const std::vector<int> ps = input["p"].as_int_vector();
  const std::vector<int> weights = input["weights"].as_int_vector();
  TracedArray tally = t.array("tally", std::vector<int>(options, 0));
  TracedList samples = t.list("answers");
  const int winner = vote(tally, samples, prng, samples_wanted, truth, ps[0], weights);
  t.note("Answer " + std::to_string(truth) + " is the right one, and " + std::to_string(tally.peek(truth)) + " of the " +
         std::to_string(samples_wanted) + " answers gave it: the vote picks answer " + std::to_string(winner) +
         ", which is " + (winner == truth ? "right" : "wrong"));
  std::vector<std::string> series;
  for (int p : ps) series.push_back("p = " + std::to_string(p) + "%");
  TracedPlot chart = t.plot("accuracy", series, "answers per vote", "votes that are right, %");
  t.note("Now measure: for each size of vote, " + std::to_string(trials) +
         " separate votes, for each chance p of a single right answer");
  accuracy_chart(chart, prng, input["sizes"].as_int_vector(), trials, options, truth, ps, weights);
}

ALGOVIZ_TOPIC("agents/self-consistency-voting", run)

}  // namespace
