// Elementary functions that give the same bits in every language: the same operations in the same
// order as impl/cpp/include/algoviz/fmath.hpp. Built with -ffp-contract=off.
#include "algoviz/fmath.h"

#include <math.h>

static const double LN2_HI = 0.6931471803691238;
static const double LN2_LO = 1.9082149292705877e-10;
static const double INV_LN2 = 1.4426950408889634;
static const double PIO2_HI = 1.5707963267341256;
static const double PIO2_LO = 6.077100506506192e-11;
static const double TWO_OVER_PI = 0.6366197723675814;
static const double SQRT2 = 1.4142135623730951;
static const double SQRT_HALF = 0.7071067811865476;

// Write x as k * pi/2 + r with r in [-pi/4, pi/4]; return k mod 4 and set r.
static int reduce(double x, double *r) {
  double k = floor(x * TWO_OVER_PI + 0.5);
  *r = (x - k * PIO2_HI) - k * PIO2_LO;
  long long quarter = (long long)k;
  return (int)(((quarter % 4) + 4) % 4);
}

static double sin_small(double r) {
  double r2 = r * r;
  double p = 1.0;
  for (int n = 15; n > 1; n -= 2) p = 1.0 - r2 * p / ((n - 1) * n);
  return r * p;
}

static double cos_small(double r) {
  double r2 = r * r;
  double p = 1.0;
  for (int n = 16; n > 0; n -= 2) p = 1.0 - r2 * p / ((n - 1) * n);
  return p;
}

double av_exp(double x) {
  if (x > 709.0) x = 709.0;
  if (x < -745.0) return 0.0;
  double kf = floor(x * INV_LN2 + 0.5);
  double r = (x - kf * LN2_HI) - kf * LN2_LO;
  double p = 1.0;
  for (int n = 13; n > 0; --n) p = 1.0 + r * p / n;
  int k = (int)kf;
  for (; k > 0; --k) p *= 2.0;
  for (; k < 0; ++k) p *= 0.5;
  return p;
}

double av_log(double x) {
  int k = 0;
  while (x >= SQRT2) {
    x *= 0.5;
    ++k;
  }
  while (x < SQRT_HALF) {
    x *= 2.0;
    --k;
  }
  double s = (x - 1.0) / (x + 1.0);
  double s2 = s * s;
  double p = 0.0;
  for (int n = 21; n > 1; n -= 2) p = (p + 1.0 / n) * s2;
  return k * LN2_HI + (2.0 * s * (1.0 + p) + k * LN2_LO);
}

double av_sin(double x) {
  double r = 0.0;
  switch (reduce(x, &r)) {
    case 0: return sin_small(r);
    case 1: return cos_small(r);
    case 2: return -sin_small(r);
    default: return -cos_small(r);
  }
}

double av_cos(double x) {
  double r = 0.0;
  switch (reduce(x, &r)) {
    case 0: return cos_small(r);
    case 1: return -sin_small(r);
    case 2: return -cos_small(r);
    default: return sin_small(r);
  }
}

double av_tanh(double x) {
  if (x > 20.0) return 1.0;
  if (x < -20.0) return -1.0;
  if (-1.0 < x && x < 1.0) {
    // Near zero, sinh / cosh from their series; the formula below would lose digits.
    double x2 = x * x;
    double s = 1.0;
    double c = 1.0;
    for (int n = 19; n > 1; n -= 2) {
      s = 1.0 + x2 * s / ((n - 1) * n);
      c = 1.0 + x2 * c / ((n - 2) * (n - 1));
    }
    return x * s / c;
  }
  double e = av_exp(2.0 * x);
  return (e - 1.0) / (e + 1.0);
}

double av_sigmoid(double x) { return 1.0 / (1.0 + av_exp(-x)); }
