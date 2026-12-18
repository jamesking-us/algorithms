// Successive halving: give every configuration a small training budget, keep the best scoring part,
// multiply the budget and repeat, so that most of the budget goes to the configurations that look best.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The score a configuration would reach after some epochs of training, without measurement noise:
// it rises towards `final_score`, quickly at first, at a rate set by `speed`.
double learning_curve(double final_score, double speed, int epochs) {
  return final_score * (1.0 - fmath::exp(-speed * epochs));
}

// A score as a whole number, for a bar; never below zero.
int rounded(double score) { return score > 0.0 ? static_cast<int>(score + 0.5) : 0; }

// The configurations in order of score, best first; equal scores keep their order. An insertion sort.
std::vector<int> ranked(const std::vector<int>& alive, const std::vector<double>& score) {
  std::vector<int> order = alive;
  for (int i = 1; i < static_cast<int>(order.size()); i++) {
    const int moving = order[i];
    int j = i;
    while (j > 0 && score[order[j - 1]] < score[moving]) {
      order[j] = order[j - 1];
      j--;
    }
    order[j] = moving;
  }
  return order;
}

struct Outcome {
  int winner;
  int spent;                 // epochs of training in all
  std::vector<int> trained;  // the epochs each configuration was given
};

// Run the rungs until one configuration is left.
//
// Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not had
// yet. At the full budget the best one left wins outright.
Outcome successive_halving(const std::vector<double>& finals, const std::vector<double>& speeds, double noise,
                           int keep_percent, int min_budget, int growth, int max_budget, Prng& prng, Tracer& t) {
  const int count = static_cast<int>(finals.size());
  TracedArray bars = t.array("score", std::vector<int>(finals.size(), 0));
  TracedPlot chart = t.plot("budget", {"successive halving", "train all fully"}, "rung", "epochs spent");
  std::vector<double> score(finals.size(), 0.0);
  std::vector<int> trained(finals.size(), 0);  // the epochs each configuration has had
  std::vector<int> alive;
  for (int config = 0; config < count; config++) {
    alive.push_back(config);
  }
  int budget = min_budget < max_budget ? min_budget : max_budget;
  int spent = 0;
  int rung = 0;
  while (true) {
    rung++;
    if (alive.size() == 1) {
      budget = max_budget;  // the last one left is trained to the end
    }
    t.set("rung", rung);
    t.set("epochs each", budget);
    for (int config : alive) {
      spent += budget - trained[config];
      trained[config] = budget;
      score[config] = learning_curve(finals[config], speeds[config], budget) + noise * prng.next_gaussian();
      bars.set(config, rounded(score[config]));
    }
    t.set("epochs spent", spent);
    chart.add("successive halving", rung, spent);
    chart.add("train all fully", rung, count * max_budget);
    if (alive.size() == 1) {
      break;
    }
    int keep = static_cast<int>(alive.size()) * keep_percent / 100;
    if (keep < 1 || budget == max_budget) {
      keep = 1;
    }
    t.note("Rung " + std::to_string(rung) + " is scored. Trained: " + std::to_string(alive.size()) +
           ", kept: " + std::to_string(keep) +
           ", eliminated: " + std::to_string(static_cast<int>(alive.size()) - keep));
    const std::vector<int> order = ranked(alive, score);
    std::vector<bool> kept(finals.size(), false);
    for (int position = 0; position < keep; position++) {
      kept[order[position]] = true;
    }
    std::vector<int> left;
    for (int config : alive) {
      if (kept[config]) {
        left.push_back(config);
      } else {
        bars.mark(config, "rejected");
      }
    }
    alive = left;
    if (alive.size() == 1 && budget == max_budget) {
      break;
    }
    budget = budget * growth < max_budget ? budget * growth : max_budget;
  }
  bars.mark(alive[0], "done");
  return {alive[0], spent, trained};
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Eliminated");
  t.legend("done", "Winner");
  t.legend("target", "Best at the full budget");
  std::vector<double> finals;
  std::vector<double> speeds;
  for (const Json& config : input["configurations"].as_array()) {
    finals.push_back(config[0].as_double());
    speeds.push_back(config[1].as_double());
  }
  const int count = static_cast<int>(finals.size());
  const int max_budget = static_cast<int>(input["max_budget"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Outcome outcome = successive_halving(
      finals, speeds, input["noise"].as_double(), static_cast<int>(input["keep_percent"].as_int()),
      static_cast<int>(input["min_budget"].as_int()), static_cast<int>(input["growth"].as_int()), max_budget, prng, t);
  const int winner = outcome.winner;

  // What nobody running the search gets to see: every configuration trained to the end, without noise.
  std::vector<double> truth;
  std::vector<int> shown;
  for (int config = 0; config < count; config++) {
    truth.push_back(learning_curve(finals[config], speeds[config], max_budget));
    shown.push_back(rounded(truth[config]));
  }
  int best = 0;
  for (int config = 1; config < count; config++) {
    if (truth[config] > truth[best]) {
      best = config;
    }
  }
  TracedArray reveal = t.array("score at the full budget", shown);
  reveal.mark(best, "target");
  reveal.mark(winner, "done");
  const std::string cost = "The search spent " + std::to_string(outcome.spent) + " epochs; training all " +
                           std::to_string(count) + " fully takes " + std::to_string(count * max_budget);
  if (winner == best) {
    t.note("Configuration " + std::to_string(winner) + " won and is also the best at the full budget. " + cost);
  } else {
    t.note("Configuration " + std::to_string(winner) + " won with " + std::to_string(rounded(truth[winner])) +
           " at the full budget, but configuration " + std::to_string(best) + " would have reached " +
           std::to_string(rounded(truth[best])) + ": it was eliminated after " +
           std::to_string(outcome.trained[best]) + " of " + std::to_string(max_budget) + " epochs. " + cost);
  }
}

ALGOVIZ_TOPIC("optimization/successive-halving", run)

}  // namespace
