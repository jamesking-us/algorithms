// Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//
// Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
// patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
// each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.)
// Recall updates one unit at a time, in a random order: the unit takes the sign of its input, the weighted
// sum of all the others. Each such update can only lower the energy E = -1/2 * sum of w_ij * s_i * s_j, so
// the state slides downhill until no unit wants to change.
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Units = std::vector<int>;
using Weights = std::vector<std::vector<int>>;

const char* state_of(int unit) { return unit == 1 ? "frontier" : "visited"; }  // on, off

// Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself.
Weights store(const std::vector<Units>& patterns) {
  const std::size_t units = patterns[0].size();
  Weights weights(units, std::vector<int>(units, 0));
  for (std::size_t i = 0; i < units; i++) {
    for (std::size_t j = 0; j < units; j++) {
      if (i != j) {
        int total = 0;
        for (const Units& pattern : patterns) total += pattern[i] * pattern[j];
        weights[i][j] = total;
      }
    }
  }
  return weights;
}

// The input to unit i: the weighted sum of every other unit's state.
int field(const Weights& weights, const Units& state, std::size_t i) {
  int total = 0;
  for (std::size_t j = 0; j < state.size(); j++) total += weights[i][j] * state[j];
  return total;
}

// E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys.
int energy(const Weights& weights, const Units& state) {
  int total = 0;
  for (std::size_t i = 0; i < state.size(); i++) total += state[i] * field(weights, state, i);
  return -total / 2;  // the sum counts every pair twice, so it is even
}

// Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made.
int recall(const Weights& weights, Units& state, TracedGrid& picture, TracedPlot& chart, Tracer& t, int max_sweeps,
           Prng& prng) {
  const int units = static_cast<int>(state.size());
  const int cols = picture.cols();
  int updates = 0;
  for (int sweep = 1; sweep <= max_sweeps; sweep++) {
    t.set("sweep", sweep);
    std::vector<int> order(static_cast<std::size_t>(units));
    std::iota(order.begin(), order.end(), 0);
    prng.shuffle(order);  // asynchronous: a fresh random order every sweep
    int flips = 0;
    for (int i : order) {
      picture.get(i / cols, i % cols);
      const int h = field(weights, state, static_cast<std::size_t>(i));
      int wanted = state[i];
      if (h > 0) {
        wanted = 1;
      } else if (h < 0) {
        wanted = -1;  // an input of exactly 0 leaves the unit as it is
      }
      updates++;
      if (wanted != state[i]) {
        state[i] = wanted;
        picture.mark(i / cols, i % cols, state_of(wanted));
        flips++;
        chart.add("energy", updates, energy(weights, state));
      }
    }
    t.set("flips", flips);
    if (flips == 0) {
      t.note("A whole sweep changed nothing: the state is a minimum of the energy");
      return sweep;
    }
  }
  return max_sweeps;
}

// A picture of '#' (on, +1) and '.' (off, -1), read row by row.
Units to_units(const Json& rows) {
  Units units;
  for (const Json& row : rows.as_array()) {
    for (char ch : row.as_string()) units.push_back(ch == '#' ? 1 : -1);
  }
  return units;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "On (+1)");
  t.legend("visited", "Off (-1)");
  std::vector<Units> patterns;
  for (const Json& rows : input["patterns"].as_array()) patterns.push_back(to_units(rows));
  const int rows = static_cast<int>(input["start"].size());
  const int cols = static_cast<int>(input["start"][0].as_string().size());
  const Json blank(Json::Object{{"cells", Json(std::vector<std::string>(static_cast<std::size_t>(rows), std::string(static_cast<std::size_t>(cols), '.')))}});
  for (std::size_t p = 0; p < patterns.size(); p++) {
    TracedGrid shown = t.grid("pattern " + std::to_string(p + 1), blank);
    for (int i = 0; i < rows * cols; i++) {
      if (patterns[p][static_cast<std::size_t>(i)] == 1) shown.mark(i / cols, i % cols, state_of(1));
    }
  }
  const Weights weights = store(patterns);
  t.note("Stored " + std::to_string(patterns.size()) + " patterns: each weight is the sum of x_i * x_j over them");

  Units state = to_units(input["start"]);
  TracedGrid picture = t.grid("state", blank);
  for (int i = 0; i < rows * cols; i++) picture.mark(i / cols, i % cols, state_of(state[static_cast<std::size_t>(i)]));
  TracedPlot chart = t.plot("energy", {"energy"}, "update", "energy");
  chart.add("energy", 0, energy(weights, state));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  recall(weights, state, picture, chart, t, static_cast<int>(input["max_sweeps"].as_int()), prng);

  // Which stored pattern, if any, came back? A pattern's negative is a minimum too.
  const int units = static_cast<int>(state.size());
  for (std::size_t p = 0; p < patterns.size(); p++) {
    int overlap = 0;
    for (int i = 0; i < units; i++) overlap += state[static_cast<std::size_t>(i)] * patterns[p][static_cast<std::size_t>(i)];
    t.set("overlap " + std::to_string(p + 1), overlap);
    if (overlap == units) {
      t.note("Recalled pattern " + std::to_string(p + 1) + " exactly");
    } else if (overlap == -units) {
      t.note("Recalled the negative of pattern " + std::to_string(p + 1) +
             ": flipping every unit leaves the energy unchanged");
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/hopfield-network", run)

}  // namespace
