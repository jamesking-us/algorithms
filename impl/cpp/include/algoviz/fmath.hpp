// Elementary functions that give the same bits in every language.
//
// The standard exp, log, sin, cos and tanh are allowed to differ in the last digit between
// languages and platforms, and a single different digit can change which way a randomized
// algorithm goes. These versions use only +, -, * and /, which IEEE 754 defines exactly, in
// the same order in all four tracer libraries, so they always agree. They are accurate to
// about 15 significant digits. Square root, floor, abs, min and max are exact everywhere:
// use the standard ones. Build with -ffp-contract=off so the compiler does not fuse
// multiply-adds.
#pragma once

#include <cmath>

namespace algoviz::fmath {

inline constexpr double PI = 3.141592653589793;

namespace detail {
inline constexpr double LN2_HI = 0.6931471803691238;
inline constexpr double LN2_LO = 1.9082149292705877e-10;
inline constexpr double INV_LN2 = 1.4426950408889634;
inline constexpr double PIO2_HI = 1.5707963267341256;
inline constexpr double PIO2_LO = 6.077100506506192e-11;
inline constexpr double TWO_OVER_PI = 0.6366197723675814;
inline constexpr double SQRT2 = 1.4142135623730951;
inline constexpr double SQRT_HALF = 0.7071067811865476;

// Write x as k * pi/2 + r with r in [-pi/4, pi/4]; return k mod 4 and set r.
inline int reduce(double x, double& r) {
  double k = std::floor(x * TWO_OVER_PI + 0.5);
  r = (x - k * PIO2_HI) - k * PIO2_LO;
  long long quarter = static_cast<long long>(k);
  return static_cast<int>(((quarter % 4) + 4) % 4);
}

inline double sin_small(double r) {
  double r2 = r * r;
  double p = 1.0;
  for (int n = 15; n > 1; n -= 2) p = 1.0 - r2 * p / ((n - 1) * n);
  return r * p;
}

inline double cos_small(double r) {
  double r2 = r * r;
  double p = 1.0;
  for (int n = 16; n > 0; n -= 2) p = 1.0 - r2 * p / ((n - 1) * n);
  return p;
}
}  // namespace detail

inline double exp(double x) {
  if (x > 709.0) x = 709.0;
  if (x < -745.0) return 0.0;
  double kf = std::floor(x * detail::INV_LN2 + 0.5);
  double r = (x - kf * detail::LN2_HI) - kf * detail::LN2_LO;
  double p = 1.0;
  for (int n = 13; n > 0; --n) p = 1.0 + r * p / n;
  int k = static_cast<int>(kf);
  for (; k > 0; --k) p *= 2.0;
  for (; k < 0; ++k) p *= 0.5;
  return p;
}

// Natural logarithm. x must be positive.
inline double log(double x) {
  int k = 0;
  while (x >= detail::SQRT2) {
    x *= 0.5;
    ++k;
  }
  while (x < detail::SQRT_HALF) {
    x *= 2.0;
    --k;
  }
  double s = (x - 1.0) / (x + 1.0);
  double s2 = s * s;
  double p = 0.0;
  for (int n = 21; n > 1; n -= 2) p = (p + 1.0 / n) * s2;
  return k * detail::LN2_HI + (2.0 * s * (1.0 + p) + k * detail::LN2_LO);
}

inline double sin(double x) {
  double r = 0.0;
  switch (detail::reduce(x, r)) {
    case 0: return detail::sin_small(r);
    case 1: return detail::cos_small(r);
    case 2: return -detail::sin_small(r);
    default: return -detail::cos_small(r);
  }
}

inline double cos(double x) {
  double r = 0.0;
  switch (detail::reduce(x, r)) {
    case 0: return detail::cos_small(r);
    case 1: return -detail::sin_small(r);
    case 2: return -detail::cos_small(r);
    default: return detail::sin_small(r);
  }
}

inline double tanh(double x) {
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
  double e = exp(2.0 * x);
  return (e - 1.0) / (e + 1.0);
}

// The logistic function 1 / (1 + e^-x).
inline double sigmoid(double x) { return 1.0 / (1.0 + exp(-x)); }

}  // namespace algoviz::fmath
