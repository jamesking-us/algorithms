// CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//
// Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
// atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
// factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
// to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
// gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//
// Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BITS = 16;
const long long ONE = 1LL << BITS;  // 1.0 in fixed point
// atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.
const long long ANGLES[] = {51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2};
const long long QUARTER_TURN = 102944;  // π/2 in units of 2^−16
enum Column { ATAN, D, X, Y, LEFT };    // the columns of the steps table

// The square root by Newton's iteration.
//
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point.
long long gain(int steps) {
  double k = 1.0;
  double scale = 1.0;
  for (int i = 0; i < steps; i++) {
    k /= square_root(1.0 + scale * scale);
    scale /= 2.0;
  }
  return static_cast<long long>(k * static_cast<double>(ONE) + 0.5);
}

// A fixed-point number as a double.
double real(long long value) { return static_cast<double>(value) / static_cast<double>(ONE); }

// A fixed-point angle in radians, in degrees.
double degrees(long long angle) { return real(angle) * 180.0 / fmath::PI; }

// Return (cos, sin) of the fixed-point angle, in fixed point. |angle| must be at most π.
//
// With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
// length without the final multiplication.
std::pair<long long, long long> cordic(long long angle, int steps, bool prescale, TracedGrid& table,
                                       TracedPlane& plane, TracedPlot& chart, Tracer& t) {
  const long long k = gain(steps);
  t.set("K", real(k));
  long long x = prescale ? k : ONE;
  long long y = 0;
  long long z = angle;  // the angle still to turn
  // The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
  if (z > QUARTER_TURN) {
    const long long old_x = x;
    x = -y;
    y = old_x;
    z -= QUARTER_TURN;
    t.note("More than 90° to go: turn a quarter first, which only swaps x and y");
  } else if (z < -QUARTER_TURN) {
    const long long old_x = x;
    x = y;
    y = -old_x;
    z += QUARTER_TURN;
    t.note("More than 90° the other way: turn a quarter first, which only swaps x and y");
  }
  int tip = plane.add(real(x), real(y), "start");
  plane.path("vector", {{0.0, 0.0}, {real(x), real(y)}}, false, "active");
  chart.add("angle left", 0, degrees(z));
  for (int i = 0; i < steps; i++) {
    const int d = z >= 0 ? 1 : -1;  // turn towards the target
    table.set_real(i, ATAN, degrees(ANGLES[i]));
    table.set(i, D, d);
    const long long next_x = x - d * (y >> i);  // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
    const long long next_y = y + d * (x >> i);
    x = next_x;
    y = next_y;
    z -= d * ANGLES[i];
    table.set_real(i, X, real(x));
    table.set_real(i, Y, real(y));
    table.set_real(i, LEFT, degrees(z));
    chart.add("angle left", i + 1, degrees(z));
    plane.mark(tip, "visited");
    tip = plane.add(real(x), real(y), std::to_string(i + 1));
    plane.path("vector", {{0.0, 0.0}, {real(x), real(y)}}, false, "active");
  }
  if (!prescale) {
    t.set("length", square_root(real(x) * real(x) + real(y) * real(y)));
    x = (x * k) >> BITS;  // undo the stretching of all the steps at once
    y = (y * k) >> BITS;
    t.note("Multiply by K to undo the stretch of every step: the vector returns to the unit circle");
  } else {
    t.note("The vector started K long, so the stretch of the steps has brought it to the unit circle");
  }
  plane.mark(tip, "visited");
  tip = plane.add(real(x), real(y), "cos, sin", "diamond");
  plane.mark(tip, "path");
  plane.path("vector", {{0.0, 0.0}, {real(x), real(y)}}, false, "path");
  t.set("cos", real(x));
  t.set("sin", real(y));
  return {x, y};
}

// Points around the circle of radius 1, where the answer lies.
std::vector<std::pair<double, double>> unit_circle(int segments) {
  std::vector<std::pair<double, double>> circle;
  for (int k = 0; k < segments; k++) {
    const double angle = 2.0 * fmath::PI * k / segments;
    circle.push_back({fmath::cos(angle), fmath::sin(angle)});
  }
  return circle;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Vector");
  t.legend("path", "Result");
  const int steps = static_cast<int>(input["steps"].as_int());
  const double radians = input["degrees"].as_double() * fmath::PI / 180.0;
  const long long angle = radians >= 0 ? static_cast<long long>(radians * static_cast<double>(ONE) + 0.5)
                                       : -static_cast<long long>(-radians * static_cast<double>(ONE) + 0.5);
  t.set("angle", input["degrees"].as_double());
  TracedPlane plane = t.plane("rotation", input["plane"]);
  plane.path("unit circle", unit_circle(48), true);
  plane.path("target", {{0.0, 0.0}, {1.2 * fmath::cos(radians), 1.2 * fmath::sin(radians)}});
  std::vector<std::string> rows;
  for (int i = 0; i < steps; i++) {
    rows.push_back(std::to_string(i));
  }
  TracedGrid table = t.table("steps", rows, {"atan 2^-i (°)", "d", "x", "y", "angle left (°)"});
  TracedPlot chart = t.plot("angle", {"angle left"}, "step", "degrees");
  const bool prescale = input.contains("prescale") && input["prescale"].as_bool();
  cordic(angle, steps, prescale, table, plane, chart, t);
}

ALGOVIZ_TOPIC("mathematics/cordic", run)

}  // namespace
