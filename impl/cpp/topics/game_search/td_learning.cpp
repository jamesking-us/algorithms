// TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
// right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
// every step the estimate of the state it left moves towards the reward plus the estimate of the
// state it reached: the target is bootstrapped from the estimates themselves.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A learning rate as at most two decimals, e.g. 0.1 or 0.05.
std::string rate_label(double rate) {
  int hundredths = static_cast<int>(rate * 100.0 + 0.5);
  int whole = hundredths / 100;
  int fraction = hundredths % 100;
  if (fraction % 10 == 0) return std::to_string(whole) + "." + std::to_string(fraction / 10);
  return std::to_string(whole) + "." + (fraction < 10 ? "0" : "") + std::to_string(fraction);
}

std::vector<std::string> column_names(const std::vector<double>& rates) {
  std::vector<std::string> columns;
  for (double rate : rates) columns.push_back("α = " + rate_label(rate));
  return columns;
}

std::vector<std::string> state_labels(const TracedGraph& chain) {
  std::vector<std::string> labels;
  for (int s = 1; s + 1 < chain.size(); s++) labels.push_back(chain.label(s));
  return labels;
}

std::vector<std::string> with_true(std::vector<std::string> columns) {
  columns.insert(columns.begin(), "true");
  return columns;
}

// Estimates of every state's value, one set per learning rate, all learning from the same walks.
// Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
class RandomWalk {
 public:
  RandomWalk(TracedGraph& chain, std::vector<double> rates, std::uint64_t seed, Tracer& t)
      : chain_(&chain),
        rates_(std::move(rates)),
        prng_(seed),
        t_(&t),
        n_(chain.size() - 2),
        columns_(column_names(rates_)),
        table_(t.table("values", state_labels(chain), with_true(columns_))),
        chart_(t.plot("error", columns_, "episode", "mean error")) {
    // Every estimate starts at 0.5; the ends are worth nothing once reached.
    for (std::size_t k = 0; k < rates_.size(); k++) {
      std::vector<double> v(static_cast<std::size_t>(n_ + 2), 0.5);
      v.front() = 0.0;
      v.back() = 0.0;
      value_.push_back(v);
    }
    for (int s = 1; s <= n_; s++) {
      table_.set_real(s - 1, 0, true_value(s));
      for (std::size_t k = 0; k < rates_.size(); k++) table_.set_real(s - 1, static_cast<int>(k) + 1, at(k, s));
      chain.set_value(s, at(0, s));
    }
    chain.label_edge(n_, n_ + 1, "+1");
  }

  // Run the episodes. The first `shown` are recorded step by step, the rest only every
  // `every` episodes, by what they changed.
  void learn(int episodes, int shown, int every) {
    std::vector<std::vector<double>> on_screen = value_;
    for (int episode = 1; episode <= episodes; episode++) {
      if (episode <= shown) {
        t_->set("episode", episode);
        run_episode();
        plot_errors(episode);
        if (episode == 1) first_lesson();
        if (episode == shown && shown < episodes) {
          t_->note("From here on the trace skips ahead, showing the estimates every " + std::to_string(every) +
                   " episodes");
          on_screen = value_;
          t_->pause();  // the episodes run on, but their steps are not recorded
        }
      } else {
        run_episode();
        if (episode % every == 0 || episode == episodes) {
          t_->resume();
          t_->set("episode", episode);
          show_changes(on_screen);
          plot_errors(episode);
          on_screen = value_;
          t_->pause();
        }
      }
    }
    t_->resume();
  }

 private:
  double& at(std::size_t k, int s) { return value_[k][static_cast<std::size_t>(s)]; }

  // The chance of leaving by the right end from state s: s / (n + 1).
  double true_value(int s) const { return static_cast<double>(s) / (n_ + 1); }

  // The mean distance of the estimates for rate k from the true values.
  double error(std::size_t k) {
    double total = 0.0;
    for (int s = 1; s <= n_; s++) total += std::abs(at(k, s) - true_value(s));
    return total / n_;
  }

  // Walk from the middle to an end, updating after every step. Returns the steps taken.
  int run_episode() {
    int s = (n_ + 1) / 2;
    chain_->mark_node(s, "active");
    int steps = 0;
    while (0 < s && s <= n_) {
      int step = prng_.next_int(2);
      int after = step == 0 ? s - 1 : s + 1;
      chain_->mark_node(s, "idle");
      chain_->mark_node(after, "active");
      double reward = after == n_ + 1 ? 1.0 : 0.0;
      for (std::size_t k = 0; k < rates_.size(); k++) {
        double target = reward + at(k, after);  // bootstrapped: the reward plus the estimate of where the walk went
        double delta = target - at(k, s);
        t_->set("TD error, " + columns_[k], delta);
        at(k, s) += rates_[k] * delta;
        table_.set_real(s - 1, static_cast<int>(k) + 1, at(k, s));
      }
      chain_->set_value(s, at(0, s));
      s = after;
      steps++;
    }
    chain_->mark_node(s, "idle");
    for (std::size_t k = 0; k < rates_.size(); k++) t_->set("TD error, " + columns_[k], nullptr);
    return steps;
  }

  // After the first episode, say which estimates moved, if only one did.
  void first_lesson() {
    std::vector<int> changed;
    for (int s = 1; s <= n_; s++) {
      if (at(0, s) != 0.5) changed.push_back(s);
    }
    if (changed.size() == 1) {
      t_->note("Only " + chain_->label(changed[0]) +
               " changed: with every estimate at 0.5 and no reward on the way, the TD error is 0 until the walk "
               "reaches an end");
    }
  }

  void plot_errors(int episode) {
    for (std::size_t k = 0; k < rates_.size(); k++) chart_.add(columns_[k], episode, error(k));
  }

  // Bring the table and the chain up to date, given the estimates they showed last.
  void show_changes(const std::vector<std::vector<double>>& on_screen) {
    for (int s = 1; s <= n_; s++) {
      const auto i = static_cast<std::size_t>(s);
      for (std::size_t k = 0; k < rates_.size(); k++) {
        if (at(k, s) != on_screen[k][i]) table_.set_real(s - 1, static_cast<int>(k) + 1, at(k, s));
      }
      if (at(0, s) != on_screen[0][i]) chain_->set_value(s, at(0, s));
    }
  }

  TracedGraph* chain_;
  std::vector<double> rates_;
  Prng prng_;
  Tracer* t_;
  int n_;
  std::vector<std::string> columns_;
  TracedGrid table_;
  TracedPlot chart_;
  std::vector<std::vector<double>> value_;
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "Walker");
  TracedGraph chain = t.graph("chain", input["chain"]);
  std::vector<double> rates;
  for (const Json& rate : input["rates"].as_array()) rates.push_back(rate.as_double());
  RandomWalk walk(chain, rates, static_cast<std::uint64_t>(input["seed"].as_int()), t);
  walk.learn(static_cast<int>(input["episodes"].as_int()), static_cast<int>(input["shown"].as_int()),
             static_cast<int>(input["every"].as_int()));
}

ALGOVIZ_TOPIC("game-search/td-learning", run)

}  // namespace
