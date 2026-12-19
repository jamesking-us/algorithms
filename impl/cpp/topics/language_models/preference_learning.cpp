// Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
// model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
// answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
// reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
// pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//
// The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
// (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
// generator. The fitting and the DPO updates are the real computations, on five answers.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kQuality = 0, kLength = 1, kReward = 2, kReference = 3;  // then one policy column per beta

using Pair = std::pair<int, int>;  // (preferred answer, other answer)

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

// Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow.
std::vector<double> softmax(const std::vector<double>& logits) {
  double top = logits[0];
  for (double value : logits) {
    if (value > top) top = value;
  }
  std::vector<double> weights;
  for (double value : logits) weights.push_back(fmath::exp(value - top));
  double total = 0.0;
  for (double weight : weights) total += weight;
  for (double& weight : weights) weight /= total;
  return weights;
}

// The answers from the highest score to the lowest; equal scores keep their order.
std::vector<int> order_by(const std::vector<double>& scores) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(scores.size()); i++) {
    std::size_t k = order.size();
    while (k > 0 && scores[static_cast<std::size_t>(order[k - 1])] < scores[static_cast<std::size_t>(i)]) k--;
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(k), i);
  }
  return order;
}

// The scripted labeller: pick two different answers and return (preferred, other).
Pair label(Prng& prng, const std::vector<double>& quality, const std::vector<int>& length, double noise, double length_bias) {
  const int n = static_cast<int>(quality.size());
  const int i = prng.next_int(n);
  int j = prng.next_int(n - 1);
  if (j >= i) j++;
  const std::size_t a = static_cast<std::size_t>(i);
  const std::size_t b = static_cast<std::size_t>(j);
  double gap = (quality[a] + length_bias * length[a]) - (quality[b] + length_bias * length[b]);
  const double g = prng.next_gaussian();
  gap += noise * g;
  return gap > 0.0 ? Pair{i, j} : Pair{j, i};
}

// Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model.
std::vector<double> fit_rewards(const std::vector<Pair>& pairs, int n, int epochs, double rate, TracedPlot& chart,
                                const std::vector<std::string>& names, int every) {
  std::vector<double> reward(static_cast<std::size_t>(n), 0.0);
  for (int epoch = 1; epoch <= epochs; epoch++) {
    std::vector<double> gradient(static_cast<std::size_t>(n), 0.0);
    for (const auto& [winner, loser] : pairs) {
      // How surprised the model still is.
      const double push = 1.0 - fmath::sigmoid(reward[static_cast<std::size_t>(winner)] - reward[static_cast<std::size_t>(loser)]);
      gradient[static_cast<std::size_t>(winner)] += push;
      gradient[static_cast<std::size_t>(loser)] -= push;
    }
    for (std::size_t k = 0; k < reward.size(); k++) reward[k] += rate * gradient[k] / static_cast<double>(pairs.size());
    if (epoch % every == 0 || epoch == 1) {
      for (int k = 0; k < n; k++) chart.add(names[static_cast<std::size_t>(k)], epoch, reward[static_cast<std::size_t>(k)]);
    }
  }
  return reward;
}

// DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
// beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
// The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs.
std::vector<double> train_dpo(const std::vector<Pair>& pairs, const std::vector<double>& reference, double beta, int epochs,
                              double rate, TracedGrid& table, int column) {
  const std::size_t n = reference.size();
  std::vector<double> logits = reference;
  int shown = 1;  // the next epoch after which the table is brought up to date
  for (int epoch = 1; epoch <= epochs; epoch++) {
    std::vector<double> gradient(n, 0.0);
    for (const auto& [winner, loser] : pairs) {
      const std::size_t w = static_cast<std::size_t>(winner);
      const std::size_t l = static_cast<std::size_t>(loser);
      const double margin = beta * ((logits[w] - logits[l]) - (reference[w] - reference[l]));
      const double push = beta * (1.0 - fmath::sigmoid(margin));
      gradient[w] += push;
      gradient[l] -= push;
    }
    for (std::size_t k = 0; k < n; k++) logits[k] += rate * gradient[k] / static_cast<double>(pairs.size());
    if (epoch == shown || epoch == epochs) {
      const std::vector<double> policy = softmax(logits);
      for (std::size_t k = 0; k < n; k++) table.set_real(static_cast<int>(k), column, policy[k]);
      shown *= 2;
    }
  }
  return softmax(logits);
}

// A probability as a whole number of percent, rounded to the nearest.
int percent(double p) { return static_cast<int>(p * 100.0 + 0.5); }

std::string ranking(const std::vector<int>& order, const std::vector<std::string>& names) {
  std::string text;
  for (std::size_t i = 0; i < order.size(); i++) {
    if (i > 0) text += " > ";
    text += names[static_cast<std::size_t>(order[i])];
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Ranked as truly");
  t.legend("rejected", "Ranked out of place");
  const Json& answers = input["answers"];
  const int n = static_cast<int>(answers.size());
  std::vector<std::string> names;
  std::vector<std::string> rows;
  std::vector<double> quality;
  std::vector<int> length;
  for (const Json& a : answers.as_array()) {
    names.push_back(a["name"].as_string());
    rows.push_back(a["name"].as_string() + ": " + a["text"].as_string());
    quality.push_back(a["quality"].as_double());
    length.push_back(static_cast<int>(a["length"].as_int()));
  }
  std::vector<double> betas;
  for (const Json& b : input["betas"].as_array()) betas.push_back(b.as_double());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  TracedGrid wins = t.table("wins", names, names);
  std::vector<std::string> columns = {"quality", "length", "reward", "reference"};
  for (double b : betas) columns.push_back("policy beta=" + decimal(b));
  TracedGrid table = t.table("answers", rows, columns);
  std::vector<double> reference;
  for (const Json& x : input["reference"].as_array()) reference.push_back(x.as_double());
  const std::vector<double> start = softmax(reference);
  for (int k = 0; k < n; k++) {
    const std::size_t i = static_cast<std::size_t>(k);
    table.set_real(k, kQuality, quality[i]);
    table.set(k, kLength, length[i]);
    table.set_real(k, kReference, start[i]);
  }
  std::vector<std::vector<int>> counts(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), 0));
  std::vector<Pair> pairs;
  const int comparisons = static_cast<int>(input["comparisons"].as_int());
  for (int c = 0; c < comparisons; c++) {
    const auto [winner, loser] = label(prng, quality, length, input["noise"].as_double(), input["length_bias"].as_double());
    pairs.emplace_back(winner, loser);
    const int count = ++counts[static_cast<std::size_t>(winner)][static_cast<std::size_t>(loser)];
    wins.set(winner, loser, count);
  }
  TracedPlot chart = t.plot("reward model", names, "epoch", "reward");
  const int every = static_cast<int>(input["show_every"].as_int());
  const std::vector<double> reward =
      fit_rewards(pairs, n, static_cast<int>(input["epochs"].as_int()), input["rate"].as_double(), chart, names, every);
  const std::vector<int> learned = order_by(reward);
  const std::vector<int> truth = order_by(quality);
  for (int place = 0; place < n; place++) {
    const int k = learned[static_cast<std::size_t>(place)];
    table.set_real(k, kReward, reward[static_cast<std::size_t>(k)]);
    table.mark(k, kReward, k == truth[static_cast<std::size_t>(place)] ? "done" : "rejected");
  }
  const std::string verdict = learned == truth ? "the same order" : "a different order";
  t.note("Rewards rank the answers " + ranking(learned, names) + "; their hidden quality ranks them " +
         ranking(truth, names) + ": " + verdict);
  for (int b = 0; b < static_cast<int>(betas.size()); b++) {
    const double beta = betas[static_cast<std::size_t>(b)];
    const std::vector<double> policy = train_dpo(pairs, reference, beta, static_cast<int>(input["dpo_epochs"].as_int()),
                                                 input["dpo_rate"].as_double(), table, kReference + 1 + b);
    // The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
    std::vector<double> shifted;
    for (int k = 0; k < n; k++) shifted.push_back(reference[static_cast<std::size_t>(k)] + reward[static_cast<std::size_t>(k)] / beta);
    const std::vector<double> target = softmax(shifted);
    const std::size_t top = static_cast<std::size_t>(order_by(policy)[0]);
    t.note("DPO with beta = " + decimal(beta) + ": the policy gives " + names[top] + " " + std::to_string(percent(policy[top])) +
           "% (the reference gave " + std::to_string(percent(start[top])) + "%). Reweighting the reference by " +
           "exp(reward / beta) predicts " + std::to_string(percent(target[top])) + "%");
  }
}

ALGOVIZ_TOPIC("language-models/preference-learning", run)

}  // namespace
