// The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The cheapest sequence of states and what it costs.
struct Decoding {
  int cost;
  std::vector<int> path;
};

// Return the cost of the cheapest sequence of states that explains the observations, and that sequence.
//
// Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
// whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
// start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
// of seeing symbol o while in state s. There must be at least one observation.
Decoding viterbi(const std::vector<std::string>& states, const std::vector<std::string>& symbols,
                 const std::vector<int>& start, const std::vector<std::vector<int>>& transition,
                 const std::vector<std::vector<int>>& emission, const std::vector<int>& observations, Tracer& t) {
  const int n = static_cast<int>(states.size());
  const int steps = static_cast<int>(observations.size());
  std::string seen;
  std::vector<std::string> row_labels, col_labels;
  for (int o : observations) {
    seen += (seen.empty() ? "" : " ") + symbols[o];
    col_labels.push_back(symbols[o].substr(0, 1));
  }
  t.set("observations", seen);
  for (int s = 0; s < n; s++) {
    row_labels.push_back(std::to_string(s) + " " + states[s].substr(0, 1));  // tiles are narrow: a number and an initial
  }
  TracedGrid cost = t.table("cost", row_labels, col_labels);  // cost[s][k]: the cheapest way to be in state s at step k
  TracedGrid source = t.table("from", row_labels, col_labels);  // from[s][k]: the state before s on that cheapest way
  for (int s = 0; s < n; s++) {
    cost.set(s, 0, start[s] + emission[s][observations[0]]);
  }

  for (int k = 1; k < steps; k++) {
    for (int s = 0; s < n; s++) {
      int best = -1, best_from = 0;
      for (int r = 0; r < n; r++) {  // the cheapest way to arrive in s: through which state r?
        const int arrive = cost.get(r, k - 1) + transition[r][s];
        if (best == -1 || arrive < best) {  // on a tie the earlier state stays
          best = arrive;
          best_from = r;
        }
      }
      cost.set(s, k, best + emission[s][observations[k]]);
      source.set(s, k, best_from);
    }
  }

  // The cheapest cell of the last column ends the best sequence.
  int last = 0;
  int total = cost.get(0, steps - 1);
  for (int s = 1; s < n; s++) {
    const int ending = cost.get(s, steps - 1);
    if (ending < total) {
      last = s;
      total = ending;
    }
  }
  t.set("total cost", total);

  // Walk back along the from-table: each cell names the state before it.
  std::vector<int> path(steps, 0);
  int state = last;
  for (int k = steps - 1; k >= 0; k--) {
    path[k] = state;
    cost.mark(state, k, "path");
    if (k > 0) {
      state = source.get(state, k);
    }
  }
  std::string names;
  for (int s : path) {
    names += (names.empty() ? "" : " ") + states[s];
  }
  t.set("states", names);
  return {total, path};
}

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

std::vector<std::vector<int>> matrix(const Json& rows) {
  std::vector<std::vector<int>> out;
  for (const Json& row : rows.as_array()) out.push_back(row.as_int_vector());
  return out;
}

void run(const Json& input, Tracer& t) {
  viterbi(strings(input["states"]), strings(input["symbols"]), input["start"].as_int_vector(),
          matrix(input["transition"]), matrix(input["emission"]), input["observations"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/viterbi", run)

}  // namespace
