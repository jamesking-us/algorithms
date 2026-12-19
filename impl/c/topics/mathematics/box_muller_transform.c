// Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//
// Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
// the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
// distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "algoviz/topic.h"

static const double LOWEST = -3.0;  // the histogram counts samples from -3 to 3 in bins of width 0.5
static const double WIDTH = 0.5;

// Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1).
static void box_muller(double u1, double u2, double *z0, double *z1) {
  const double radius = sqrt(-2.0 * av_log(u1));
  const double angle = 2.0 * AV_PI * u2;
  *z0 = radius * av_cos(angle);
  *z1 = radius * av_sin(angle);
}

// Add z to its bin. Return false if it lies outside the bins.
static bool count(AvArray *histogram, double z) {
  const int position = (int)floor((z - LOWEST) / WIDTH);
  if (position < 0 || position >= av_array_size(histogram)) {
    return false;
  }
  av_array_set(histogram, position, av_array_peek(histogram, position) + 1);
  return true;
}

// Draw `pairs` uniform pairs, transform each and count the results. Return the normal numbers in order.
static AvReals sample(int pairs, AvPrng *prng, AvPlane *uniform, AvPlane *normal, AvArray *histogram, AvTracer *t) {
  AvReals values = {0};
  int outside = 0;
  for (int pair = 0; pair < pairs; pair++) {
    const double u1 = 1.0 - av_prng_next_double(prng);  // next_double is in [0, 1); log needs u1 > 0
    const double u2 = av_prng_next_double(prng);
    const int quarter = (int)floor(u2 * 4.0);  // which quarter turn the angle falls in, shown as a colour on both planes
    const int before = av_plane_add(uniform, u1, u2);
    av_plane_group(uniform, before, quarter);
    double z0;
    double z1;
    box_muller(u1, u2, &z0, &z1);
    const int after = av_plane_add(normal, z0, z1);
    av_plane_group(normal, after, quarter);
    const double zs[] = {z0, z1};
    for (int k = 0; k < 2; k++) {
      const double z = zs[k];
      av_push(&values, z);
      if (!count(histogram, z)) {
        outside++;
      }
    }
  }
  double total = 0.0;
  for (int k = 0; k < values.len; k++) {
    total += values.items[k];
  }
  const double mean = total / (double)values.len;
  double spread = 0.0;
  for (int k = 0; k < values.len; k++) {
    const double z = values.items[k];
    spread += (z - mean) * (z - mean);
  }
  av_set(t, "samples", av_int(values.len));
  av_set(t, "mean", av_real(mean));
  av_set(t, "variance", av_real(spread / (double)values.len));
  av_set(t, "outside the bins", av_int(outside));
  return values;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *uniform = av_plane(
      t, "uniform pairs",
      av_json_parse("{\"x_min\": 0, \"x_max\": 1, \"y_min\": 0, \"y_max\": 1, \"x_label\": \"u1\", \"y_label\": \"u2\"}"));
  AvPlane *normal = av_plane(t, "normal pairs",
                             av_json_parse("{\"x_min\": -3.5, \"x_max\": 3.5, \"y_min\": -3.5, \"y_max\": 3.5, "
                                           "\"x_label\": \"z0\", \"y_label\": \"z1\"}"));
  AvArray *histogram = av_array(t, "histogram", AV_NEW(int, 12), 12);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  sample((int)av_get_int(input, "pairs"), &prng, uniform, normal, histogram, t);
}

ALGOVIZ_TOPIC("mathematics/box-muller-transform", run);
