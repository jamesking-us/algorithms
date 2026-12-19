// Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
// test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
// between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
// down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
// rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
// task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
// rule from the shared Prng.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int ONLY_A = 1, ONLY_B = 2;                    // rows of the outcomes table, between "both pass" and "both fail"
const int BETTER = 1, NO_BETTER = -1, UNDECIDED = 0;  // how a test ends
const int PEEKING = 0, ONCE = 1, SEQUENTIAL = 2;      // the rows of the table of experiments
const int FIXED_CAP = 600;                            // the largest fixed-size test searched for

struct Outcome {
  int a;  // 1 if the first system passed the task, else 0
  int b;
};

// Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system passes
// it when its skill, moved up or down by as much as `luck`, is above the difficulty.
Outcome run_task(int skill_a, int skill_b, int luck, Prng& prng) {
  const int difficulty = prng.next_int(100);
  const int luck_a = prng.next_int(2 * luck + 1) - luck;
  const int luck_b = prng.next_int(2 * luck + 1) - luck;
  return {skill_a + luck_a > difficulty ? 1 : 0, skill_b + luck_b > difficulty ? 1 : 0};
}

// The chance of k or more successes in n tries that each succeed with chance p: the sum of the
// binomial terms from n down to k, each made from the one above it.
double upper_tail(int n, int k, double p) {
  double term = 1.0;
  for (int i = 0; i < n; i++) term *= p;  // p^n, the chance that every try succeeds
  double total = 0.0;
  for (int j = n; j >= k; j--) {
    total += term;
    term = term * j / (n - j + 1) * (1.0 - p) / p;
  }
  return total;
}

// The smallest number of disagreements at which a test planned in advance has the same two error
// rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
// reaches with probability at most alpha, and it must then catch a real margin with probability at
// least 1 - beta. Returns 0 if none up to FIXED_CAP does.
int fixed_size(double p1, double alpha, double beta) {
  for (int n = 1; n <= FIXED_CAP; n++) {
    // Walk c down from n while the chance of c or more wins by luck stays within alpha.
    double null_term = 1.0;
    double real_term = 1.0;
    for (int i = 0; i < n; i++) {
      null_term *= 0.5;
      real_term *= p1;
    }
    double null_tail = 0.0;
    double power = 0.0;
    int c = n;
    while (c >= 0 && null_tail + null_term <= alpha) {
      null_tail += null_term;
      power += real_term;
      null_term = null_term * c / (n - c + 1);
      real_term = real_term * c / (n - c + 1) * (1.0 - p1) / p1;
      c--;
    }
    if (power >= 1.0 - beta) return n;
  }
  return 0;
}

// Wald's test between "B wins half the disagreements" and "B wins p1 of them".
struct Sprt {
  double win;     // what a disagreement B wins adds to the ratio
  double loss;    // what one A wins adds: a negative number
  double accept;  // at or above this: B is better
  double reject;  // at or below this: B is no better
  double ratio = 0.0;

  Sprt(double p1, double alpha, double beta)
      : win(fmath::log(p1 / 0.5)),
        loss(fmath::log((1.0 - p1) / 0.5)),
        accept(fmath::log((1.0 - beta) / alpha)),
        reject(fmath::log(beta / (1.0 - alpha))) {}

  // Take in one task and say whether the test has ended.
  int update(int a, int b) {
    if (b > a) {
      ratio += win;
    } else if (a > b) {
      ratio += loss;
    }
    if (ratio >= accept) return BETTER;
    if (ratio <= reject) return NO_BETTER;
    return UNDECIDED;
  }
};

// A probability to three decimal places, written the same way in every language.
std::string thousandths(double value) {
  const int shown = static_cast<int>(value * 1000.0 + 0.5);
  std::string digits = std::to_string(shown % 1000);
  while (digits.size() < 3) digits = "0" + digits;
  return std::to_string(shown / 1000) + "." + digits;
}

struct Ended {
  int verdict;
  int tasks;   // tasks used
  int wins_a;  // disagreements that went to A
  int wins_b;
};

// Run tasks until the ratio crosses a boundary or the limit is reached.
Ended sequential_test(Sprt& sprt, int limit, int skill_a, int skill_b, int luck, Prng& prng, TracedGrid& outcomes,
                      TracedPlot& chart) {
  std::array<int, 4> counts = {0, 0, 0, 0};
  int verdict = UNDECIDED;
  int tasks = 0;
  while (tasks < limit && verdict == UNDECIDED) {
    const Outcome o = run_task(skill_a, skill_b, luck, prng);
    tasks++;
    const int row = 2 * (1 - o.a) + (1 - o.b);
    counts[static_cast<std::size_t>(row)]++;
    outcomes.set(row, 0, counts[static_cast<std::size_t>(row)]);
    verdict = sprt.update(o.a, o.b);
    chart.add("evidence", tasks, sprt.ratio);
  }
  return {verdict, tasks, counts[ONLY_A], counts[ONLY_B]};
}

void show_sequential(const Json& input, Tracer& t) {
  t.legend("active", "A disagreement: counts as evidence");
  const double alpha = static_cast<double>(input["alpha"].as_int()) / 100.0;
  const double beta = static_cast<double>(input["beta"].as_int()) / 100.0;
  const double p1 = static_cast<double>(input["margin"].as_int()) / 100.0;
  const int limit = static_cast<int>(input["limit"].as_int());
  Sprt sprt(p1, alpha, beta);
  TracedGrid outcomes = t.table("outcomes", {"both pass", "only A", "only B", "both fail"}, {"tasks"});
  outcomes.mark(ONLY_A, 0, "active");
  outcomes.mark(ONLY_B, 0, "active");
  TracedPlot chart = t.plot("log likelihood ratio", {"evidence", "B is better", "B is no better"}, "task",
                            "log likelihood ratio");
  chart.add("B is better", 0, sprt.accept);
  chart.add("B is better", limit, sprt.accept);
  chart.add("B is no better", 0, sprt.reject);
  chart.add("B is no better", limit, sprt.reject);
  chart.add("evidence", 0, 0.0);
  const int planned = fixed_size(p1, alpha, beta);
  t.set("a fixed-size test needs (disagreements)",
        planned > 0 ? Json(planned) : Json("more than " + std::to_string(FIXED_CAP)));
  t.note("Each task only B passes moves the evidence up, each task only A passes moves it down further, and "
         "a task both pass or both fail leaves it where it is. The test stops at the first line it reaches");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Ended ended = sequential_test(sprt, limit, static_cast<int>(input["skill_a"].as_int()),
                                      static_cast<int>(input["skill_b"].as_int()),
                                      static_cast<int>(input["luck"].as_int()), prng, outcomes, chart);
  t.set("tasks used", ended.tasks);
  t.set("disagreements used", ended.wins_a + ended.wins_b);
  const std::string tasks = std::to_string(ended.tasks);
  const std::string split = std::to_string(ended.wins_b) + " of the " + std::to_string(ended.wins_a + ended.wins_b) +
                            " disagreements went to B";
  if (ended.verdict == BETTER) {
    t.set("verdict", "B is better");
    t.note("After " + tasks + " tasks " + split + " and the evidence crosses the upper line: stop and call B better");
  } else if (ended.verdict == NO_BETTER) {
    t.set("verdict", "B is no better");
    t.note("After " + tasks + " tasks " + split + " and the evidence crosses the lower line: stop and call B no better");
  } else {
    t.set("verdict", "undecided");
    t.note("The limit of " + std::to_string(limit) + " tasks is reached with the evidence still between the lines: " +
           split + ", too close to either claim to settle it");
  }
}

struct Experiment {
  int stopped_at;   // the task at which a peeker stops, 0 if never
  bool once;        // one test at the end calls B better
  bool sequential;  // the sequential test does
  double p_value;   // at the end
};

// One experiment of `limit` tasks, read three ways. With a chart, the p-value is drawn after every
// disagreement.
Experiment one_experiment(int limit, int skill_a, int skill_b, int luck, double p1, double alpha, double beta,
                          Prng& prng, TracedPlot* chart) {
  Sprt sprt(p1, alpha, beta);
  int sequential = UNDECIDED;
  int wins_a = 0;
  int wins_b = 0;
  int stopped_at = 0;
  double p_value = 1.0;
  for (int task = 1; task <= limit; task++) {
    const Outcome o = run_task(skill_a, skill_b, luck, prng);
    if (sequential == UNDECIDED) sequential = sprt.update(o.a, o.b);
    if (o.a == o.b) continue;
    if (o.b > o.a) {
      wins_b++;
    } else {
      wins_a++;
    }
    // The ordinary test: how often would chance alone give B this many of the disagreements?
    p_value = upper_tail(wins_a + wins_b, wins_b, 0.5);
    if (chart != nullptr) chart->add("p-value", task, p_value);
    if (stopped_at == 0 && p_value < alpha) stopped_at = task;
  }
  return {stopped_at, p_value < alpha, sequential == BETTER, p_value};
}

void show_peeking(const Json& input, Tracer& t) {
  const double alpha = static_cast<double>(input["alpha"].as_int()) / 100.0;
  const double beta = static_cast<double>(input["beta"].as_int()) / 100.0;
  const double p1 = static_cast<double>(input["margin"].as_int()) / 100.0;
  const int limit = static_cast<int>(input["limit"].as_int());
  const int experiments = static_cast<int>(input["experiments"].as_int());
  const int skill_a = static_cast<int>(input["skill_a"].as_int());
  const int skill_b = static_cast<int>(input["skill_b"].as_int());
  const int luck = static_cast<int>(input["luck"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  TracedPlot first = t.plot("p-value in experiment 1", {"p-value", "threshold"}, "task", "p-value");
  first.add("threshold", 0, alpha);
  first.add("threshold", limit, alpha);
  TracedGrid declared = t.table("experiments that call B better",
                                {"peek after every task", "one test at the end", "sequential test"},
                                {"count", "percent"});
  TracedPlot rate = t.plot("called better (percent of experiments)", {"peeking", "one test", "sequential"},
                           "experiments", "percent");
  std::array<int, 3> counts = {0, 0, 0};
  std::array<int, 3> shown = {-1, -1, -1};
  const int batch = std::max(experiments / 15, 1);
  for (int e = 1; e <= experiments; e++) {
    const Experiment x =
        one_experiment(limit, skill_a, skill_b, luck, p1, alpha, beta, prng, e == 1 ? &first : nullptr);
    if (e == 1 && x.stopped_at > 0) {
      t.note("Experiment 1: after task " + std::to_string(x.stopped_at) + " the p-value is below " +
             thousandths(alpha) +
             ". Someone who checks after every task stops here and reports that B is better. Left to run, the same "
             "experiment ends with p = " +
             thousandths(x.p_value));
    } else if (e == 1) {
      t.note("Experiment 1: the p-value never drops below " + thousandths(alpha) +
             ", so checking after every task changes nothing this time. It ends with p = " + thousandths(x.p_value));
    }
    if (x.stopped_at > 0) counts[PEEKING]++;
    if (x.once) counts[ONCE]++;
    if (x.sequential) counts[SEQUENTIAL]++;
    if (e == 1 || e % batch == 0 || e == experiments) {
      t.set("experiments", e);
      for (int row = 0; row < 3; row++) {
        const std::size_t r = static_cast<std::size_t>(row);
        if (counts[r] != shown[r]) {
          declared.set(row, 0, counts[r]);
          shown[r] = counts[r];
        }
      }
      rate.add("peeking", e, 100.0 * counts[PEEKING] / e);
      rate.add("one test", e, 100.0 * counts[ONCE] / e);
      rate.add("sequential", e, 100.0 * counts[SEQUENTIAL] / e);
    }
  }
  for (int row = 0; row < 3; row++) {
    declared.set(row, 1, (200 * counts[static_cast<std::size_t>(row)] + experiments) / (2 * experiments));
  }
  const bool same = skill_a == skill_b;
  t.note("Of " + std::to_string(experiments) + " experiments, checking after every task calls B better in " +
         std::to_string(counts[PEEKING]) + ", one test at the end in " + std::to_string(counts[ONCE]) +
         " and the sequential test in " + std::to_string(counts[SEQUENTIAL]) + ". " +
         (same ? "The two systems are the same, so every one of those is a false alarm"
               : "The two systems really differ here, so these are not all false alarms"));
}

void run(const Json& input, Tracer& t) {
  if (input["mode"].as_string() == "peeking") {
    show_peeking(input, t);
  } else {
    show_sequential(input, t);
  }
}

ALGOVIZ_TOPIC("agents/sequential-testing", run)

}  // namespace
