// The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//
// Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
// neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a magnet
// at temperature T visits: pick a random spin and work out the change dE that flipping it would make. Flip it if
// dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large domains that all
// point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
#include "algoviz/topic.h"

// An n-by-n lattice of spins, row by row.
typedef struct {
  int *s;
  int n;
} Spins;

#define SPIN(spins, r, c) ((spins)->s[(r) * (spins)->n + (c)])

// The mark of a spin: up or down.
static const char *state(int spin) { return spin == 1 ? "frontier" : "visited"; }

// The sum of the four neighbouring spins; the lattice wraps round at the edges.
static int neighbour_sum(const Spins *spins, int r, int c) {
  const int n = spins->n;
  return SPIN(spins, (r + n - 1) % n, c) + SPIN(spins, r, (c + 1) % n) + SPIN(spins, (r + 1) % n, c) +
         SPIN(spins, r, (c + n - 1) % n);
}

// -(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below.
static int energy(const Spins *spins) {
  const int n = spins->n;
  int total = 0;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      total -= SPIN(spins, r, c) * (SPIN(spins, r, (c + 1) % n) + SPIN(spins, (r + 1) % n, c));
    }
  }
  return total;
}

// One Metropolis step: the spin tried, the energy change of flipping it and whether it flipped.
typedef struct {
  int r;
  int c;
  int delta;
  bool flip;
} Attempt;

static Attempt attempt(Spins *spins, double temperature, AvPrng *prng) {
  const int n = spins->n;
  const int r = av_prng_next_int(prng, n);
  const int c = av_prng_next_int(prng, n);
  const int delta = 2 * SPIN(spins, r, c) * neighbour_sum(spins, r, c);
  const bool flip = delta <= 0 || av_prng_next_double(prng) < av_exp(-delta / temperature);
  if (flip) {
    SPIN(spins, r, c) = -SPIN(spins, r, c);
  }
  return (Attempt){r, c, delta, flip};
}

// Run `sweeps` sweeps. The first `detailed` attempts are shown one by one; after that the lattice is redrawn
// once at the end of every sweep.
static void metropolis(AvGrid *lattice, AvPlot *chart, AvTracer *t, Spins *spins, double temperature, int sweeps,
                       int detailed, AvPrng *prng) {
  const int n = spins->n;
  int e = energy(spins);
  int m = 0;
  for (int k = 0; k < n * n; k++) m += spins->s[k];
  Spins shown = {AV_NEW(int, n * n), n};  // the lattice as last drawn
  memcpy(shown.s, spins->s, sizeof(int) * (size_t)(n * n));
  av_set(t, "energy", av_int(e));
  av_set(t, "magnetisation", av_int(m));
  av_plot_add(chart, "energy", 0, (double)e / (n * n));
  av_plot_add(chart, "magnetisation", 0, (double)m / (n * n));
  for (int sweep = 1; sweep <= sweeps; sweep++) {
    for (int k = 0; k < n * n; k++) {
      const int step = (sweep - 1) * n * n + k;
      if (step == detailed) {
        av_notef(t, "From here on the lattice is redrawn once per sweep of %d attempts.", n * n);
      }
      if (step >= detailed) {
        av_pause(t);
      }
      const Attempt a = attempt(spins, temperature, prng);
      av_grid_mark(lattice, a.r, a.c, "active");
      if (a.flip) {
        e += a.delta;
        m += 2 * SPIN(spins, a.r, a.c);
        av_set(t, "energy", av_int(e));
      }
      av_grid_mark(lattice, a.r, a.c, state(SPIN(spins, a.r, a.c)));
      if (step < detailed) {
        SPIN(&shown, a.r, a.c) = SPIN(spins, a.r, a.c);
      }
    }
    av_resume(t);
    for (int r = 0; r < n; r++) {
      for (int c = 0; c < n; c++) {
        if (SPIN(&shown, r, c) != SPIN(spins, r, c)) {
          SPIN(&shown, r, c) = SPIN(spins, r, c);
          av_grid_mark(lattice, r, c, state(SPIN(spins, r, c)));
        }
      }
    }
    av_set(t, "sweep", av_int(sweep));
    av_set(t, "energy", av_int(e));
    av_set(t, "magnetisation", av_int(m));
    av_plot_add(chart, "energy", sweep, (double)e / (n * n));
    av_plot_add(chart, "magnetisation", sweep, (double)m / (n * n));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Spin up");
  av_legend(t, "visited", "Spin down");
  av_legend(t, "active", "Trying to flip");
  const int n = (int)av_get_int(input, "size");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Spins spins = {AV_NEW(int, n * n), n};
  for (int k = 0; k < n * n; k++) spins.s[k] = 1;
  if (strcmp(av_get_str(input, "start"), "random") == 0) {
    for (int k = 0; k < n * n; k++) spins.s[k] = 1 - 2 * av_prng_next_int(&prng, 2);
  }
  AvJson *spec = av_json_object();
  AvJson *cells = av_json_put(spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, n + 1);
  memset(line, '.', (size_t)n);
  for (int r = 0; r < n; r++) {
    av_json_push(cells, av_str(line));
  }
  AvGrid *lattice = av_grid(t, "lattice", spec);
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      av_grid_mark(lattice, r, c, state(SPIN(&spins, r, c)));
    }
  }
  const char *series[] = {"energy", "magnetisation"};
  AvPlot *chart = av_plot(t, "measurements", series, 2, "sweep", "per spin");
  const double temperature = av_get_real(input, "temperature");
  av_set(t, "T", av_real(temperature));
  metropolis(lattice, chart, t, &spins, temperature, (int)av_get_int(input, "sweeps"),
             (int)av_get_int(input, "detailed"), &prng);
}

ALGOVIZ_TOPIC("simulation/ising-model", run);
