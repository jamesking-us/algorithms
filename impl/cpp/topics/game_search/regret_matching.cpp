// Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//
// After each round a player asks, for every action: how much better would I have done had I played that instead?
// These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
// uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
// average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Payoff = std::vector<std::vector<int>>;

// A player's cumulative regrets and the sum of the strategies it has played.
struct Learner {
  std::vector<int> regrets;
  std::vector<double> strategy_sum;

  explicit Learner(int actions)
      : regrets(static_cast<std::size_t>(actions), 0), strategy_sum(static_cast<std::size_t>(actions), 0.0) {}

  int positive() const {
    int total = 0;
    for (int r : regrets) {
      if (r > 0) total += r;
    }
    return total;
  }

  // Each action in proportion to its positive regret; uniform when no regret is positive.
  std::vector<double> strategy() const {
    const int total = positive();
    std::vector<double> mix;
    for (int r : regrets) {
      if (total == 0) {
        mix.push_back(1.0 / static_cast<double>(regrets.size()));
      } else {
        mix.push_back(static_cast<double>(r > 0 ? r : 0) / total);
      }
    }
    return mix;
  }

  // Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive regret.
  int choose(Prng& prng) const {
    const int total = positive();
    if (total == 0) return prng.next_int(static_cast<int>(regrets.size()));
    int ticket = prng.next_int(total);
    for (std::size_t a = 0; a < regrets.size(); a++) {
      if (regrets[a] > 0) {
        if (ticket < regrets[a]) return static_cast<int>(a);
        ticket -= regrets[a];
      }
    }
    return static_cast<int>(regrets.size()) - 1;
  }

  std::vector<double> average(int rounds) const {
    std::vector<double> mix;
    for (double s : strategy_sum) mix.push_back(s / rounds);
    return mix;
  }
};

// An action drawn with probability proportional to its weight.
int fixed_choice(Prng& prng, const std::vector<int>& weights) {
  int total = 0;
  for (int w : weights) total += w;
  int ticket = prng.next_int(total);
  for (std::size_t a = 0; a < weights.size(); a++) {
    if (ticket < weights[a]) return static_cast<int>(a);
    ticket -= weights[a];
  }
  return static_cast<int>(weights.size()) - 1;
}

// The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every column (the
// second player is then indifferent) and summing to 1. Solved by Gaussian elimination; an empty list if the system
// is singular or the answer has a negative entry.
std::vector<double> equilibrium(const Payoff& payoff) {
  const std::size_t n = payoff.size();
  std::vector<std::vector<double>> rows;
  for (std::size_t j = 0; j < n; j++) {
    std::vector<double> row;
    for (std::size_t i = 0; i < n; i++) row.push_back(static_cast<double>(payoff[i][j]));
    row.push_back(-1.0);
    row.push_back(0.0);
    rows.push_back(row);
  }
  std::vector<double> last(n, 1.0);
  last.push_back(0.0);
  last.push_back(1.0);
  rows.push_back(last);
  const std::size_t size = n + 1;
  for (std::size_t col = 0; col < size; col++) {
    std::size_t pivot = col;
    for (std::size_t r = col + 1; r < size; r++) {
      if (std::fabs(rows[r][col]) > std::fabs(rows[pivot][col])) pivot = r;
    }
    if (std::fabs(rows[pivot][col]) < 1e-12) return {};
    std::swap(rows[col], rows[pivot]);
    for (std::size_t r = 0; r < size; r++) {
      if (r == col) continue;
      const double factor = rows[r][col] / rows[col][col];
      for (std::size_t c = col; c <= size; c++) rows[r][c] -= factor * rows[col][c];
    }
  }
  std::vector<double> x;
  for (std::size_t i = 0; i < n; i++) x.push_back(rows[i][size] / rows[i][i]);
  for (double p : x) {
    if (p < -1e-9) return {};
  }
  return x;
}

int percent(double p) { return static_cast<int>(p * 100.0 + 0.5); }

std::vector<TracedArray> make_bars(Tracer& t, const std::vector<std::string>& names, int learners) {
  std::vector<TracedArray> bars;
  for (int p = 0; p < learners; p++) {
    bars.push_back(
        t.labelled_array("player " + std::to_string(p + 1) + " regrets", std::vector<int>(names.size(), 0), names));
  }
  return bars;
}

std::vector<std::string> chart_series(const std::vector<std::string>& names) {
  std::vector<std::string> series;
  for (const std::string& name : names) series.push_back(name + " average");
  series.push_back(names[0] + " now");
  return series;
}

// What is on screen: each learner's regrets, the strategies table and the first player's average strategy.
struct Board {
  Tracer& t;
  std::vector<std::string> names;
  std::vector<TracedArray> bars;
  TracedGrid table;
  TracedPlot chart;

  Board(Tracer& tracer, const std::vector<std::string>& actions, int learners)
      : t(tracer),
        names(actions),
        bars(make_bars(tracer, actions, learners)),
        table(tracer.table("strategies", {"P1 now", "P1 average", "P2 now", "P2 average"}, actions)),
        chart(tracer.plot("player 1 strategy", chart_series(actions), "round", "probability",
                          {.y_min = 0, .y_max = 1})) {}

  void show(const std::vector<Learner>& players, const std::vector<double>& fixed, int rounds) {
    t.set("round", rounds);
    for (std::size_t p = 0; p < bars.size(); p++) {
      for (std::size_t a = 0; a < names.size(); a++) bars[p].set(static_cast<int>(a), players[p].regrets[a]);
    }
    for (std::size_t p = 0; p < 2; p++) {
      const std::vector<double> now = p < players.size() ? players[p].strategy() : fixed;
      const std::vector<double> average = p < players.size() ? players[p].average(rounds) : fixed;
      const int row = 2 * static_cast<int>(p);
      for (std::size_t a = 0; a < names.size(); a++) {
        table.set(row, static_cast<int>(a), percent(now[a]));
        table.set(row + 1, static_cast<int>(a), percent(average[a]));
      }
    }
    plot(players, rounds);
  }

  // Add player 1's average strategy and its current chance of rock to the chart.
  void plot(const std::vector<Learner>& players, int rounds) {
    const std::vector<double> average = players[0].average(rounds);
    for (std::size_t a = 0; a < names.size(); a++) chart.add(names[a] + " average", rounds, average[a]);
    chart.add(names[0] + " now", rounds, players[0].strategy()[0]);
  }
};

std::string mix_text(const std::vector<std::string>& names, const std::vector<double>& mix) {
  std::string text;
  for (std::size_t a = 0; a < names.size(); a++) {
    if (a > 0) text += ", ";
    text += names[a] + " " + std::to_string(percent(mix[a])) + "%";
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<std::string> names;
  for (const Json& name : input["actions"].as_array()) names.push_back(name.as_string());
  Payoff payoff;  // payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
  for (const Json& row : input["payoff"].as_array()) payoff.push_back(row.as_int_vector());
  const int n = static_cast<int>(names.size());
  const bool learns = input["opponent"].is_null();  // player 2 learns too; otherwise it plays a fixed mix
  const int learners = learns ? 2 : 1;
  std::vector<int> weights;
  std::vector<double> fixed;
  if (!learns) {
    weights = input["opponent"].as_int_vector();
    int total = 0;
    for (int w : weights) total += w;
    for (int w : weights) fixed.push_back(static_cast<double>(w) / total);
  }
  std::vector<Learner> players;
  for (int p = 0; p < learners; p++) players.emplace_back(n);
  Board board(t, names, learners);
  t.legend("done", "Best reply");
  t.legend("target", "Played this round");

  if (learns) {
    const std::vector<double> target = equilibrium(payoff);
    bool same = true;
    for (std::size_t a = 1; a < target.size(); a++) {
      if (std::fabs(target[a] - target[0]) > 1e-9) same = false;
    }
    if (!target.empty() && same) {
      board.chart.reference("equilibrium, every action", target[0]);
    } else {
      for (std::size_t a = 0; a < target.size(); a++) board.chart.reference(names[a] + " at equilibrium", target[a]);
    }
    t.note("Both players start with no regrets and play uniformly at random");
  } else {
    t.note("Player 2 does not learn: it always plays " + mix_text(names, fixed));
  }

  const int rounds = static_cast<int>(input["rounds"].as_int());
  const int detail = static_cast<int>(input["detail"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const int board_every = static_cast<int>(input["board_every"].as_int());
  for (int r = 1; r <= rounds; r++) {
    std::vector<std::vector<double>> strategies;
    for (const Learner& player : players) strategies.push_back(player.strategy());
    const int first = players[0].choose(prng);
    const int second = learns ? players[1].choose(prng) : fixed_choice(prng, weights);
    const auto f = static_cast<std::size_t>(first);
    const auto s = static_cast<std::size_t>(second);
    // Regret of each action: what it would have won against what the other player did, minus what was won.
    for (std::size_t a = 0; a < static_cast<std::size_t>(n); a++) players[0].regrets[a] += payoff[a][s] - payoff[f][s];
    if (learns) {
      for (std::size_t b = 0; b < static_cast<std::size_t>(n); b++) players[1].regrets[b] += payoff[f][s] - payoff[f][b];
    }
    for (std::size_t p = 0; p < players.size(); p++) {
      for (std::size_t a = 0; a < static_cast<std::size_t>(n); a++) players[p].strategy_sum[a] += strategies[p][a];
    }
    if (r <= detail) {
      t.note("Round " + std::to_string(r) + ": player 1 plays " + names[f] + ", player 2 plays " + names[s] +
             "; player 1 wins " + std::to_string(payoff[f][s]));
      board.table.mark(0, first, "target");
      board.table.mark(2, second, "target");
      board.show(players, fixed, r);
      board.table.mark(0, first, "idle");
      board.table.mark(2, second, "idle");
    } else if (r % board_every == 0 || r == rounds) {
      board.show(players, fixed, r);
    } else if (r % every == 0) {
      board.plot(players, r);
    }
    if (r == detail) {
      t.note("From here on the chart gets a point every " + std::to_string(every) +
             " rounds, and the regrets and table are shown every " + std::to_string(board_every));
    }
  }

  const std::vector<double> average = players[0].average(rounds);
  if (!learns) {
    int best = 0;
    double best_value = 0.0;
    for (int a = 0; a < n; a++) {
      double value = 0.0;
      for (int b = 0; b < n; b++) {
        value += fixed[static_cast<std::size_t>(b)] * payoff[static_cast<std::size_t>(a)][static_cast<std::size_t>(b)];
      }
      if (a == 0 || value > best_value) {
        best = a;
        best_value = value;
      }
    }
    board.table.mark(1, best, "done");
    t.note("Against this fixed mix the best reply is " + names[static_cast<std::size_t>(best)] +
           "; regret matching plays it " + std::to_string(percent(average[static_cast<std::size_t>(best)])) +
           "% of the time on average, and the regrets of the other actions keep falling");
  } else {
    const std::string shares = mix_text(names, average);
    const std::vector<double> balance = equilibrium(payoff);
    int gap = 0;
    for (std::size_t a = 0; a < balance.size(); a++) {
      const int off = percent(average[a]) - percent(balance[a]);
      gap = std::max(gap, off >= 0 ? off : -off);
    }
    if (!balance.empty() && gap <= 5) {
      t.note("After " + std::to_string(rounds) + " rounds player 1's average strategy is " + shares +
             "; the equilibrium is " + mix_text(names, balance) +
             ". The strategy of the moment still swings from one action to another");
    } else {
      t.note("After " + std::to_string(rounds) + " rounds player 1's average strategy is " + shares +
             "; the strategy of the moment still swings from one action to another");
    }
  }
}

ALGOVIZ_TOPIC("game-search/regret-matching", run)

}  // namespace
