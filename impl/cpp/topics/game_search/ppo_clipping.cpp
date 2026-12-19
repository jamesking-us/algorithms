// PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
// batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
// ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
// starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
// the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller
// of ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left
// the band in the direction its advantage favours, that pull stops pushing.
//
// The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
// the ratios and the updates are the real computation.
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kMean = 0, kTaken = 1, kAdvantage = 2, kOld = 3, kNew = 4, kRatio = 5;  // the batch table's columns

// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
std::vector<double> softmax(const std::vector<double>& preferences) {
  double top = preferences[0];
  for (double value : preferences) {
    if (value > top) top = value;
  }
  std::vector<double> weights;
  for (double value : preferences) weights.push_back(fmath::exp(value - top));
  double total = 0.0;
  for (double weight : weights) total += weight;
  for (double& weight : weights) weight /= total;
  return weights;
}

// The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
int sample(const std::vector<double>& probabilities, double u) {
  double edge = 0.0;
  const int last = static_cast<int>(probabilities.size()) - 1;
  for (int arm = 0; arm < last; arm++) {
    edge += probabilities[arm];
    if (u < edge) return arm;
  }
  return last;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::fabs(value) * 100.0 + 0.5);
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// The average reward the policy would earn: known here because the bandit is scripted.
double expected_return(const std::vector<double>& policy, const std::vector<double>& means) {
  double total = 0.0;
  for (std::size_t arm = 0; arm < policy.size(); arm++) total += policy[arm] * means[arm];
  return total;
}

// One batch of pulls: the arms and their advantages.
struct Batch {
  std::vector<int> arms;
  std::vector<double> advantages;
};

// One training run. No epsilon means the plain, unclipped surrogate objective.
class Learner {
 public:
  Learner(const std::vector<double>& means, double noise, std::optional<double> epsilon, double rate,
          std::uint64_t seed)
      : means_(means), noise_(noise), epsilon_(epsilon), rate_(rate), prng_(seed), preference(means.size(), 0.0) {}

  // Pull `size` arms from the current policy.
  Batch collect(int size) {
    const std::vector<double> policy = softmax(preference);
    Batch batch;
    std::vector<double> rewards;
    for (int i = 0; i < size; i++) {
      const int arm = sample(policy, prng_.next_double());
      batch.arms.push_back(arm);
      const double gaussian = prng_.next_gaussian();
      rewards.push_back(means_[arm] + noise_ * gaussian);
    }
    double average = 0.0;
    for (double reward : rewards) average += reward;
    average /= size;
    for (double reward : rewards) batch.advantages.push_back(reward - average);
    return batch;
  }

  // One step of gradient ascent on the surrogate objective over the whole batch.
  void epoch(const Batch& batch, const std::vector<double>& old) {
    const std::vector<double> policy = softmax(preference);
    std::vector<double> gradient(policy.size(), 0.0);
    for (std::size_t i = 0; i < batch.arms.size(); i++) {
      const int arm = batch.arms[i];
      const double advantage = batch.advantages[i];
      const double ratio = policy[arm] / old[arm];
      if (epsilon_) {
        if (advantage > 0.0 && ratio > 1.0 + *epsilon_) continue;  // clipped: this pull has pushed its arm up enough
        if (advantage < 0.0 && ratio < 1.0 - *epsilon_) continue;  // clipped: it has pushed its arm down enough
      }
      // d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
      for (std::size_t k = 0; k < policy.size(); k++) {
        gradient[k] += advantage * ratio * ((static_cast<int>(k) == arm ? 1.0 : 0.0) - policy[k]);
      }
    }
    for (std::size_t k = 0; k < policy.size(); k++) {
      preference[k] += rate_ * gradient[k] / static_cast<double>(batch.arms.size());
    }
  }

 private:
  std::vector<double> means_;
  double noise_;
  std::optional<double> epsilon_;
  double rate_;
  Prng prng_;

 public:
  std::vector<double> preference;
};

// The arm the policy pulls most often; the first of them if several tie.
int most_likely(const std::vector<double>& policy) {
  int top = 0;
  for (std::size_t arm = 0; arm < policy.size(); arm++) {
    if (policy[arm] > policy[top]) top = static_cast<int>(arm);
  }
  return top;
}

std::optional<double> epsilon_of(const Json& run) {
  if (run["epsilon"].is_null()) return std::nullopt;
  return run["epsilon"].as_double();
}

// A whole training run, untraced. Returns the final policy.
std::vector<double> train(const std::vector<double>& means, double noise, std::optional<double> epsilon, double rate,
                          std::uint64_t seed, int iterations, int batch_size, int epochs) {
  Learner learner(means, noise, epsilon, rate, seed);
  for (int i = 0; i < iterations; i++) {
    const std::vector<double> old = softmax(learner.preference);
    const Batch batch = learner.collect(batch_size);
    for (int e = 0; e < epochs; e++) learner.epoch(batch, old);
  }
  return softmax(learner.preference);
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Outside the clip band");
  std::vector<std::string> names;
  std::vector<double> means;
  for (const Json& a : input["arms"].as_array()) {
    names.push_back(a["name"].as_string());
    means.push_back(a["mean"].as_double());
  }
  const Json::Array& runs = input["runs"].as_array();
  std::vector<std::string> run_names;
  for (const Json& r : runs) run_names.push_back(r["name"].as_string());
  const int iterations = static_cast<int>(input["iterations"].as_int());
  const int batch_size = static_cast<int>(input["batch"].as_int());
  const int epochs = static_cast<int>(input["epochs"].as_int());
  const double noise = input["noise"].as_double();
  const double rate = input["rate"].as_double();
  const auto seed = static_cast<std::uint64_t>(input["seed"].as_int());
  const int arms = static_cast<int>(means.size());
  int best = 0;
  for (int arm = 0; arm < arms; arm++) {
    if (means[arm] > means[best]) best = arm;
  }
  TracedPlot returns = t.plot("return", run_names, "iteration", "expected reward");
  returns.reference("best arm", means[best]);
  const std::optional<double> epsilon = epsilon_of(runs[0]);  // the first run is shown in detail
  TracedPlot ratios = t.plot("ratio", names, "iteration", "new / old probability", PlotOptions{.log_y = true});
  if (epsilon) {
    ratios.reference("1 + epsilon", 1.0 + *epsilon);
    if (*epsilon < 1.0) ratios.reference("1 - epsilon", 1.0 - *epsilon);  // a ratio cannot fall below 0
  }
  TracedGrid table = t.table("batch", names, {"mean", "pulls", "advantage", "old", "new", "ratio"});
  for (int arm = 0; arm < arms; arm++) table.set_real(arm, kMean, means[arm]);
  std::vector<Learner> learners;
  for (const Json& r : runs) learners.emplace_back(means, noise, epsilon_of(r), rate, seed);
  for (std::size_t r = 0; r < runs.size(); r++) {
    returns.add(run_names[r], 0, expected_return(softmax(learners[r].preference), means));
  }
  for (int iteration = 1; iteration <= iterations; iteration++) {
    t.set("iteration", iteration);
    for (std::size_t r = 0; r < runs.size(); r++) {
      Learner& learner = learners[r];
      const std::vector<double> old = softmax(learner.preference);
      const Batch batch = learner.collect(batch_size);
      for (int e = 0; e < epochs; e++) learner.epoch(batch, old);
      const std::vector<double> policy = softmax(learner.preference);
      if (r == 0) {
        for (int arm = 0; arm < arms; arm++) {
          int pulls = 0;
          double total = 0.0;
          for (std::size_t i = 0; i < batch.arms.size(); i++) {
            if (batch.arms[i] == arm) {
              pulls++;
              total += batch.advantages[i];
            }
          }
          const double ratio = policy[arm] / old[arm];
          table.set(arm, kTaken, pulls);
          if (pulls > 0) {
            table.set_real(arm, kAdvantage, total / pulls);
          } else {
            table.set_text(arm, kAdvantage, "-");
          }
          table.set_real(arm, kOld, old[arm]);
          table.set_real(arm, kNew, policy[arm]);
          table.set_real(arm, kRatio, ratio);
          const bool outside = epsilon && (ratio > 1.0 + *epsilon || ratio < 1.0 - *epsilon);
          table.mark(arm, kRatio, outside ? "rejected" : "idle");
          ratios.add(names[arm], iteration, ratio);
        }
      }
      returns.add(run_names[r], iteration, expected_return(policy, means));
    }
  }
  for (std::size_t r = 0; r < runs.size(); r++) {
    const std::vector<double> policy = softmax(learners[r].preference);
    const int top = most_likely(policy);
    t.note(run_names[r] + ": expected reward " + decimal(expected_return(policy, means)) + " of a possible " +
           decimal(means[best]) + "; the policy pulls " + names[top] + " " +
           std::to_string(static_cast<int>(policy[top] * 100.0 + 0.5)) + "% of the time");
  }
  const int trials = static_cast<int>(input["trials"].as_int());
  std::string summary;
  for (std::size_t r = 0; r < runs.size(); r++) {
    int locked = 0;
    double earned = 0.0;
    for (int trial = 1; trial <= trials; trial++) {
      const std::vector<double> policy = train(means, noise, epsilon_of(runs[r]), rate,
                                               static_cast<std::uint64_t>(trial), iterations, batch_size, epochs);
      const int top = most_likely(policy);
      if (top != best && policy[top] >= 0.9) locked++;
      earned += expected_return(policy, means);
    }
    if (r > 0) summary += "; ";
    summary += run_names[r] + " ends locked onto a worse arm in " + std::to_string(locked) + " and earns " +
               decimal(earned / trials) + " on average";
  }
  t.note("Trained again with seeds 1 to " + std::to_string(trials) + ": " + summary);
}

ALGOVIZ_TOPIC("game-search/ppo-clipping", run)

}  // namespace
