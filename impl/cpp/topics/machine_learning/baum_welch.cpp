// Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//
// Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
// the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
// rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
// state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
// moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
// probability of the observations can only go up from one round to the next.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// start[s], transition[r][s] and emission[s][o], kept in one table: one row per state.
struct Model {
  TracedGrid& table;
  int n;
  int m;

  double start(int s) const { return table.real_value(s, 0); }
  double transition(int r, int s) const { return table.real_value(r, 1 + s); }
  double emission(int s, int o) const { return table.real_value(s, 1 + n + o); }
};

// alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations).
double forward(const Model& model, TracedGrid& alpha, const std::vector<int>& observations) {
  const int steps = static_cast<int>(observations.size());
  for (int s = 0; s < model.n; s++) alpha.set_real(s, 0, model.start(s) * model.emission(s, observations[0]));
  for (int t = 1; t < steps; t++) {
    for (int s = 0; s < model.n; s++) {
      double total = 0.0;
      for (int r = 0; r < model.n; r++) total += alpha.real_value(r, t - 1) * model.transition(r, s);
      alpha.set_real(s, t, total * model.emission(s, observations[static_cast<std::size_t>(t)]));
    }
  }
  double likelihood = 0.0;
  for (int s = 0; s < model.n; s++) likelihood += alpha.real_value(s, steps - 1);
  return likelihood;
}

// beta[s][t] = P(o_t+1 .. o_T-1 | state s at t).
void backward(const Model& model, TracedGrid& beta, const std::vector<int>& observations) {
  const int last = static_cast<int>(observations.size()) - 1;
  for (int s = 0; s < model.n; s++) beta.set_real(s, last, 1.0);
  for (int t = last - 1; t >= 0; t--) {
    for (int s = 0; s < model.n; s++) {
      double total = 0.0;
      for (int r = 0; r < model.n; r++) {
        total += model.transition(s, r) * model.emission(r, observations[static_cast<std::size_t>(t + 1)]) *
                 beta.real_value(r, t + 1);
      }
      beta.set_real(s, t, total);
    }
  }
}

// Fill the counts table, laid out like the model: expected starts, moves and emissions of each state.
void expected_counts(const Model& model, const TracedGrid& alpha, const TracedGrid& beta, TracedGrid& counts,
                     const std::vector<int>& observations, double likelihood) {
  const int n = model.n;
  const int steps = static_cast<int>(observations.size());
  for (int s = 0; s < n; s++) counts.set_real(s, 0, alpha.real_value(s, 0) * beta.real_value(s, 0) / likelihood);
  for (int r = 0; r < n; r++) {
    for (int s = 0; s < n; s++) {
      double total = 0.0;  // expected number of moves r -> s: the sum over t of xi_t(r, s)
      for (int t = 0; t < steps - 1; t++) {
        total += alpha.real_value(r, t) * model.transition(r, s) *
                 model.emission(s, observations[static_cast<std::size_t>(t + 1)]) * beta.real_value(s, t + 1);
      }
      counts.set_real(r, 1 + s, total / likelihood);
    }
  }
  for (int s = 0; s < n; s++) {
    for (int o = 0; o < model.m; o++) {
      double total = 0.0;  // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
      for (int t = 0; t < steps; t++) {
        if (observations[static_cast<std::size_t>(t)] == o) total += alpha.real_value(s, t) * beta.real_value(s, t);
      }
      counts.set_real(s, 1 + n + o, total / likelihood);
    }
  }
}

// Each part of each row of the model becomes the matching counts divided by their total.
void re_estimate(Model& model, const TracedGrid& counts) {
  const int n = model.n;
  double starts = 0.0;
  for (int s = 0; s < n; s++) starts += counts.real_value(s, 0);
  for (int s = 0; s < n; s++) model.table.set_real(s, 0, counts.real_value(s, 0) / starts);
  const std::pair<int, int> parts[] = {{1, 1 + n}, {1 + n, 1 + n + model.m}};
  for (const auto& [lo, hi] : parts) {
    for (int s = 0; s < n; s++) {
      double total = 0.0;
      for (int c = lo; c < hi; c++) total += counts.real_value(s, c);
      if (total == 0.0) continue;  // the state is never visited: keep its old probabilities
      for (int c = lo; c < hi; c++) model.table.set_real(s, c, counts.real_value(s, c) / total);
    }
  }
}

// Run the rounds; show the first `shown` in full and only the log-likelihood of the others.
double baum_welch(Model& model, TracedGrid& alpha, TracedGrid& beta, TracedGrid& counts, TracedPlot& chart, Tracer& t,
                  const std::vector<int>& observations, int rounds, int shown) {
  double log_likelihood = 0.0;
  for (int round = 1; round <= rounds; round++) {
    if (round > shown) t.pause();
    const double likelihood = forward(model, alpha, observations);
    log_likelihood = fmath::log(likelihood);
    t.resume();
    chart.add("log-likelihood", round - 1, log_likelihood);
    t.set("log-likelihood", log_likelihood);
    if (round > shown) t.pause();
    backward(model, beta, observations);
    expected_counts(model, alpha, beta, counts, observations, likelihood);
    re_estimate(model, counts);
    t.resume();
    t.set("round", round);
    if (round == shown && rounds > shown) t.note("Skipping ahead: from here on only the log-likelihood is shown");
  }
  for (int r = 0; r < model.n; r++) {  // the model as it ends up, after the rounds that were not shown
    for (int c = 0; c < model.table.cols(); c++) model.table.set_real(r, c, model.table.real_value(r, c));
  }
  log_likelihood = fmath::log(forward(model, alpha, observations));
  chart.add("log-likelihood", rounds, log_likelihood);
  t.set("log-likelihood", log_likelihood);
  return log_likelihood;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> states;
  for (const Json& s : input["states"].as_array()) states.push_back(s.as_string());
  std::vector<std::string> symbols;
  for (const Json& s : input["symbols"].as_array()) symbols.push_back(s.as_string());
  const std::vector<int> observations = input["observations"].as_int_vector();
  const std::size_t n = states.size();
  std::vector<std::string> rows;
  for (std::size_t s = 0; s < n; s++) rows.push_back(states[s]);
  std::vector<std::string> columns = {"start"};
  for (std::size_t s = 0; s < n; s++) columns.push_back("to " + states[s].substr(0, 1));
  for (const std::string& symbol : symbols) columns.push_back("shows " + symbol);
  Json::Array values;
  for (std::size_t s = 0; s < n; s++) {
    Json::Array row{input["start"][s]};
    for (const Json& p : input["transition"][s].as_array()) row.push_back(p);
    for (const Json& p : input["emission"][s].as_array()) row.push_back(p);
    values.push_back(Json(row));
  }
  std::string seen;
  for (std::size_t k = 0; k < observations.size(); k++) {
    if (k > 0) seen += " ";
    seen += symbols[static_cast<std::size_t>(observations[k])];
  }
  t.set("observations", seen);
  TracedGrid table =
      t.grid("model", Json(Json::Object{{"values", Json(values)}, {"row_labels", Json(rows)}, {"col_labels", Json(columns)}}));
  std::vector<std::string> steps;
  for (int o : observations) steps.push_back(symbols[static_cast<std::size_t>(o)].substr(0, 1));
  TracedGrid alpha = t.table("forward", rows, steps);
  TracedGrid beta = t.table("backward", rows, steps);
  TracedGrid counts = t.table("expected counts", rows, columns);
  TracedPlot chart = t.plot("training", {"log-likelihood"}, "round", "log P(observations)");
  Model model{table, static_cast<int>(n), static_cast<int>(symbols.size())};
  baum_welch(model, alpha, beta, counts, chart, t, observations, static_cast<int>(input["rounds"].as_int()),
             static_cast<int>(input["shown"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/baum-welch", run)

}  // namespace
