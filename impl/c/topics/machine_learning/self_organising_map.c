// Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//
// The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
// matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
// by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
// first the chain as a whole unfolds over the data, then each unit settles on its own patch.
#include "algoviz/topic.h"

// The index of the unit closest to the sample; the earliest one if several are equally close.
static int winner(const AvPlane *plane, const int *units, int count, int sample) {
  int best = 0;
  double best_distance = 0.0;
  for (int u = 0; u < count; u++) {
    const double dx = av_plane_x(plane, units[u]) - av_plane_x(plane, sample);
    const double dy = av_plane_y(plane, units[u]) - av_plane_y(plane, sample);
    const double distance = dx * dx + dy * dy;  // squared: the order is the same and no square root is needed
    if (u == 0 || distance < best_distance) {
      best = u;
      best_distance = distance;
    }
  }
  return best;
}

// The units' positions along the chain, as x0, y0, x1, y1, ...
static double *chain(const AvPlane *plane, const int *units, int count) {
  double *positions = AV_NEW(double, 2 * count);
  for (int u = 0; u < count; u++) {
    positions[2 * u] = av_plane_x(plane, units[u]);
    positions[2 * u + 1] = av_plane_y(plane, units[u]);
  }
  return positions;
}

// Present `steps` random samples. Rate and neighbourhood width go from their first value to their second.
static void train(AvPlane *plane, AvTracer *t, const int *units, int count, const int *samples, int nsamples,
                  int steps, const double rate[2], const double width[2], AvPrng *prng) {
  int reach = -1;
  for (int step = 0; step < steps; step++) {
    const double progress = (double)step / steps;
    const double learning_rate = rate[0] + (rate[1] - rate[0]) * progress;
    const double sigma = width[0] + (width[1] - width[0]) * progress;
    // Units more than two widths along the chain from the winner are left alone.
    int limit = 0;
    while ((limit + 1) * (limit + 1) <= 4.0 * sigma * sigma && limit + 1 < count) limit++;
    if (limit != reach) {
      reach = limit;
      av_set(t, "neighbourhood", av_int(reach));
    }

    const int sample = samples[av_prng_next_int(prng, nsamples)];
    const int best = winner(plane, units, count, sample);
    av_plane_pair(plane, sample, units[best]);
    const int lo = best - reach > 0 ? best - reach : 0;
    const int hi = best + reach + 1 < count ? best + reach + 1 : count;
    for (int u = lo; u < hi; u++) {
      const int d = u - best;
      const double pull = learning_rate * av_exp(-(d * d) / (2.0 * sigma * sigma));
      const double x = av_plane_x(plane, units[u]);
      const double y = av_plane_y(plane, units[u]);
      av_plane_move(plane, units[u], x + pull * (av_plane_x(plane, sample) - x),
                    y + pull * (av_plane_y(plane, sample) - y));
    }
    av_plane_path(plane, "chain", chain(plane, units, count), count, false, NULL);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *given = av_get(input, "samples");
  const int nsamples = av_len(given);
  int *samples = AV_NEW(int, nsamples);
  for (int k = 0; k < nsamples; k++) {
    const AvJson *sample = av_at(given, k);
    samples[k] = av_plane_add(plane, av_at_real(sample, 0), av_at_real(sample, 1));
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));

  // The units start in a small random cluster in the middle of the plane.
  const double centre_x = (av_plane_x_min(plane) + av_plane_x_max(plane)) / 2.0;
  const double centre_y = (av_plane_y_min(plane) + av_plane_y_max(plane)) / 2.0;
  const double spread = (av_plane_x_max(plane) - av_plane_x_min(plane)) / 10.0;
  const int count = (int)av_get_int(input, "units");
  int *units = AV_NEW(int, count > 0 ? count : 1);
  for (int u = 0; u < count; u++) {
    const double x = centre_x + (av_prng_next_double(&prng) - 0.5) * spread;
    const double y = centre_y + (av_prng_next_double(&prng) - 0.5) * spread;
    const int unit = av_plane_add_labelled(plane, x, y, av_format("%d", u + 1), "diamond");
    av_plane_group(plane, unit, 0);
    units[u] = unit;
  }
  av_plane_path(plane, "chain", chain(plane, units, count), count, false, NULL);
  const AvJson *rates = av_get(input, "rate");
  const AvJson *widths = av_get(input, "width");
  const double rate[2] = {av_at_real(rates, 0), av_at_real(rates, 1)};
  const double width[2] = {av_at_real(widths, 0), av_at_real(widths, 1)};
  train(plane, t, units, count, samples, nsamples, (int)av_get_int(input, "steps"), rate, width, &prng);
}

ALGOVIZ_TOPIC("machine-learning/self-organising-map", run);
