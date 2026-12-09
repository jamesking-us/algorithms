// The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//
// Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
// neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a magnet
// at temperature T visits: pick a random spin and work out the change dE that flipping it would make. Flip it if
// dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large domains that all
// point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Spins = std::vector<std::vector<int>>;

// The mark of a spin: up or down.
const char* state(int spin) { return spin == 1 ? "frontier" : "visited"; }

// The sum of the four neighbouring spins; the lattice wraps round at the edges.
int neighbour_sum(const Spins& spins, int r, int c) {
  const int n = static_cast<int>(spins.size());
  return spins[(r + n - 1) % n][c] + spins[r][(c + 1) % n] + spins[(r + 1) % n][c] + spins[r][(c + n - 1) % n];
}

// -(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below.
int energy(const Spins& spins) {
  const int n = static_cast<int>(spins.size());
  int total = 0;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      total -= spins[r][c] * (spins[r][(c + 1) % n] + spins[(r + 1) % n][c]);
    }
  }
  return total;
}

// One Metropolis step. Returns the spin tried, the energy change of flipping it and whether it flipped.
std::tuple<int, int, int, bool> attempt(Spins& spins, double temperature, Prng& prng) {
  const int n = static_cast<int>(spins.size());
  const int r = prng.next_int(n);
  const int c = prng.next_int(n);
  const int delta = 2 * spins[r][c] * neighbour_sum(spins, r, c);
  const bool flip = delta <= 0 || prng.next_double() < fmath::exp(-delta / temperature);
  if (flip) {
    spins[r][c] = -spins[r][c];
  }
  return {r, c, delta, flip};
}

// Run `sweeps` sweeps. The first `detailed` attempts are shown one by one; after that the lattice is redrawn
// once at the end of every sweep.
void metropolis(TracedGrid& lattice, TracedPlot& chart, Tracer& t, Spins& spins, double temperature, int sweeps,
                int detailed, Prng& prng) {
  const int n = static_cast<int>(spins.size());
  int e = energy(spins);
  int m = 0;
  for (const auto& row : spins) {
    for (int spin : row) m += spin;
  }
  Spins shown = spins;  // the lattice as last drawn
  t.set("energy", e);
  t.set("magnetisation", m);
  chart.add("energy", 0, static_cast<double>(e) / (n * n));
  chart.add("magnetisation", 0, static_cast<double>(m) / (n * n));
  for (int sweep = 1; sweep <= sweeps; sweep++) {
    for (int k = 0; k < n * n; k++) {
      const int step = (sweep - 1) * n * n + k;
      if (step == detailed) {
        t.note("From here on the lattice is redrawn once per sweep of " + std::to_string(n * n) + " attempts.");
      }
      if (step >= detailed) {
        t.pause();
      }
      const auto [r, c, delta, flip] = attempt(spins, temperature, prng);
      lattice.mark(r, c, "active");
      if (flip) {
        e += delta;
        m += 2 * spins[r][c];
        t.set("energy", e);
      }
      lattice.mark(r, c, state(spins[r][c]));
      if (step < detailed) {
        shown[r][c] = spins[r][c];
      }
    }
    t.resume();
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (shown[r][c] != spins[r][c]) {
          shown[r][c] = spins[r][c];
          lattice.mark(r, c, state(spins[r][c]));
        }
      }
    }
    t.set("sweep", sweep);
    t.set("energy", e);
    t.set("magnetisation", m);
    chart.add("energy", sweep, static_cast<double>(e) / (n * n));
    chart.add("magnetisation", sweep, static_cast<double>(m) / (n * n));
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Spin up");
  t.legend("visited", "Spin down");
  t.legend("active", "Trying to flip");
  const int n = static_cast<int>(input["size"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Spins spins(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), 1));
  if (input["start"].as_string() == "random") {
    for (auto& row : spins) {
      for (int& spin : row) spin = 1 - 2 * prng.next_int(2);
    }
  }
  Json::Array cells;
  for (int r = 0; r < n; r++) {
    cells.emplace_back(std::string(static_cast<std::size_t>(n), '.'));
  }
  TracedGrid lattice = t.grid("lattice", Json(Json::Object{{"cells", Json(std::move(cells))}}));
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      lattice.mark(r, c, state(spins[r][c]));
    }
  }
  TracedPlot chart = t.plot("measurements", {"energy", "magnetisation"}, "sweep", "per spin");
  const double temperature = input["temperature"].as_double();
  t.set("T", temperature);
  metropolis(lattice, chart, t, spins, temperature, static_cast<int>(input["sweeps"].as_int()),
             static_cast<int>(input["detailed"].as_int()), prng);
}

ALGOVIZ_TOPIC("simulation/ising-model", run)

}  // namespace
