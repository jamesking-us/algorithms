// Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The columns of the table.
const int kRate = 0;
const int kPulls = 1;
const int kWins = 2;
const int kEstimate = 3;
const int kBound = 4;

// The square root by Newton's iteration, written out so that every language computes the same digits.
// In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) {
    return 0.0;
  }
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 40; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

std::string arm_name(int arm) { return std::string(1, static_cast<char>('A' + arm)); }

// Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise.
class Bandit {
 public:
  Bandit(std::vector<double> rates, std::string strategy, double epsilon, Prng& prng, Tracer& t)
      : rates_(std::move(rates)),
        strategy_(std::move(strategy)),
        epsilon_(epsilon),
        prng_(prng),
        t_(t),
        pulls(rates_.size(), 0),
        wins(rates_.size(), 0),
        estimate(rates_.size(), 0.0),
        bound(rates_.size(), 0.0),
        table_(t.table("arms", names(), columns())) {
    for (int arm = 0; arm < arms(); arm++) {
      table_.set_real(arm, kRate, rates_[arm]);
    }
  }

 private:
  std::vector<double> rates_;
  std::string strategy_;
  double epsilon_;
  Prng& prng_;
  Tracer& t_;

 public:
  std::vector<int> pulls;
  std::vector<int> wins;
  std::vector<double> estimate;
  std::vector<double> bound;

  // Choose an arm, pull it and learn from what it paid. Returns the arm.
  int pull() {
    const int arm = strategy_ == "ucb1" ? choose_ucb1() : choose_epsilon_greedy();
    table_.mark(arm, kEstimate, "active");
    const bool won = prng_.next_double() < rates_[arm];
    total_++;
    pulls[arm]++;
    table_.set(arm, kPulls, pulls[arm]);
    if (won) {
      wins[arm]++;
      table_.set(arm, kWins, wins[arm]);
    }
    estimate[arm] = static_cast<double>(wins[arm]) / pulls[arm];
    table_.set_real(arm, kEstimate, estimate[arm]);
    table_.mark(arm, kEstimate, "idle");
    return arm;
  }

  // Bring the table up to date, given what it showed last.
  void show(const std::vector<int>& shown_pulls, const std::vector<int>& shown_wins,
            const std::vector<double>& shown_bound) {
    for (int arm = 0; arm < arms(); arm++) {
      if (pulls[arm] != shown_pulls[arm]) {
        table_.set(arm, kPulls, pulls[arm]);
        table_.set_real(arm, kEstimate, estimate[arm]);
      }
      if (wins[arm] != shown_wins[arm]) {
        table_.set(arm, kWins, wins[arm]);
      }
      if (strategy_ == "ucb1" && bound[arm] != shown_bound[arm]) {
        table_.set_real(arm, kBound, bound[arm]);
      }
    }
  }

 private:
  int arms() const { return static_cast<int>(rates_.size()); }

  std::vector<std::string> names() const {
    std::vector<std::string> labels;
    for (int arm = 0; arm < arms(); arm++) {
      labels.push_back(arm_name(arm));
    }
    return labels;
  }

  std::vector<std::string> columns() const {
    std::vector<std::string> labels = {"true rate", "pulls", "wins", "estimate"};
    if (strategy_ == "ucb1") {
      labels.push_back("bound");
    }
    return labels;
  }

  // The arm with the highest estimate, the first of them if several are equal.
  int best_estimate() const {
    int best = 0;
    for (int arm = 1; arm < arms(); arm++) {
      if (estimate[arm] > estimate[best]) {
        best = arm;
      }
    }
    return best;
  }

  // Usually the arm that has paid best so far; with chance epsilon, any arm at random.
  int choose_epsilon_greedy() {
    if (prng_.next_double() < epsilon_) {
      t_.note("A random arm this time, to explore");
      return prng_.next_int(arms());
    }
    return best_estimate();
  }

  // Every arm once; then the arm whose estimate plus uncertainty bonus is highest.
  //
  // The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
  // shrinks as the arm is tried, so no arm is given up on for good.
  int choose_ucb1() {
    for (int arm = 0; arm < arms(); arm++) {
      if (pulls[arm] == 0) {
        return arm;
      }
    }
    int best = 0;
    for (int arm = 0; arm < arms(); arm++) {
      const double bonus = square_root(2.0 * fmath::log(static_cast<double>(total_)) / pulls[arm]);
      bound[arm] = estimate[arm] + bonus;
      table_.set_real(arm, kBound, bound[arm]);
      if (bound[arm] > bound[best]) {
        best = arm;
      }
    }
    return best;
  }

  int total_ = 0;  // pulls so far, over all arms
  TracedGrid table_;
};

// The regret to one decimal place.
std::string regret_text(double regret) {
  const int tenths = static_cast<int>(regret * 10.0 + 0.5);
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

// Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
// date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
//
// Regret is what was lost against always pulling the best arm: the best rate minus the rate of
// the arm pulled, added up. Returns how often each arm was pulled.
std::vector<int> play(const std::vector<double>& rates, const std::string& strategy, double epsilon, int pulls,
                      int shown, std::uint64_t seed, Tracer& t) {
  Prng prng(seed);
  Bandit bandit(rates, strategy, epsilon, prng, t);
  TracedPlot chart = t.plot("regret", {"regret"}, "pulls", "regret");
  int best = 0;
  for (int arm = 1; arm < static_cast<int>(rates.size()); arm++) {
    if (rates[arm] > rates[best]) {
      best = arm;
    }
  }
  double regret = 0.0;
  int next_report = 25;
  std::vector<int> shown_pulls = bandit.pulls;
  std::vector<int> shown_wins = bandit.wins;
  std::vector<double> shown_bound = bandit.bound;
  if (shown == 0) {
    t.pause();
  }
  for (int n = 1; n <= pulls; n++) {
    const int arm = bandit.pull();
    regret += rates[best] - rates[arm];
    if (n <= shown) {
      t.set("pulls", n);
    }
    t.resume();  // if it was paused: what follows is recorded
    if (n % 10 == 0) {
      chart.add("regret", n, regret);
    }
    if (n > shown && (n >= next_report || n == pulls)) {
      t.set("pulls", n);
      bandit.show(shown_pulls, shown_wins, shown_bound);
      shown_pulls = bandit.pulls;
      shown_wins = bandit.wins;
      shown_bound = bandit.bound;
      while (next_report <= n) {
        next_report = 2 * next_report;
      }
    }
    if (n == shown) {
      t.note("From here on the table is brought up to date after 25, 50, 100 pulls and so on");
      shown_pulls = bandit.pulls;
      shown_wins = bandit.wins;
      shown_bound = bandit.bound;
    }
    if (n >= shown) {
      t.pause();  // the next pull runs, but is not recorded step by step
    }
  }
  t.resume();
  t.note("After " + std::to_string(pulls) + " pulls the best arm, " + arm_name(best) + ", had " +
         std::to_string(bandit.pulls[best]) + " of them. Expected winnings lost to the other arms: " +
         regret_text(regret));
  return bandit.pulls;
}

void run(const Json& input, Tracer& t) {
  std::vector<double> rates;
  for (const Json& rate : input["arms"].as_array()) {
    rates.push_back(rate.as_double());
  }
  play(rates, input["strategy"].as_string(), input["epsilon"].as_double(), static_cast<int>(input["pulls"].as_int()),
       static_cast<int>(input["shown_pulls"].as_int()), static_cast<std::uint64_t>(input["seed"].as_int()), t);
}

ALGOVIZ_TOPIC("game-search/multi-armed-bandit", run)

}  // namespace
