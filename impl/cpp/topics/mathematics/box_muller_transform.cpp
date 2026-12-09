// Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//
// Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
// the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
// distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double LOWEST = -3.0;  // the histogram counts samples from -3 to 3 in bins of width 0.5
const double WIDTH = 0.5;

// Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1).
std::pair<double, double> box_muller(double u1, double u2) {
  const double radius = std::sqrt(-2.0 * fmath::log(u1));
  const double angle = 2.0 * fmath::PI * u2;
  return {radius * fmath::cos(angle), radius * fmath::sin(angle)};
}

// Add z to its bin. Return false if it lies outside the bins.
bool count(TracedArray& histogram, double z) {
  const int position = static_cast<int>(std::floor((z - LOWEST) / WIDTH));
  if (position < 0 || position >= histogram.size()) {
    return false;
  }
  histogram.set(position, histogram.peek(position) + 1);
  return true;
}

// Draw `pairs` uniform pairs, transform each and count the results. Return the normal numbers in order.
std::vector<double> sample(int pairs, Prng& prng, TracedPlane& uniform, TracedPlane& normal, TracedArray& histogram,
                           Tracer& t) {
  std::vector<double> values;
  int outside = 0;
  for (int pair = 0; pair < pairs; pair++) {
    const double u1 = 1.0 - prng.next_double();  // next_double is in [0, 1); log needs u1 > 0
    const double u2 = prng.next_double();
    const int quarter = static_cast<int>(std::floor(u2 * 4.0));  // which quarter turn the angle falls in, shown as a colour on both planes
    const int before = uniform.add(u1, u2);
    uniform.group(before, quarter);
    const auto [z0, z1] = box_muller(u1, u2);
    const int after = normal.add(z0, z1);
    normal.group(after, quarter);
    for (const double z : {z0, z1}) {
      values.push_back(z);
      if (!count(histogram, z)) {
        outside++;
      }
    }
  }
  double total = 0.0;
  for (const double z : values) {
    total += z;
  }
  const double mean = total / static_cast<double>(values.size());
  double spread = 0.0;
  for (const double z : values) {
    spread += (z - mean) * (z - mean);
  }
  t.set("samples", static_cast<int>(values.size()));
  t.set("mean", mean);
  t.set("variance", spread / static_cast<double>(values.size()));
  t.set("outside the bins", outside);
  return values;
}

void run(const Json& input, Tracer& t) {
  TracedPlane uniform = t.plane("uniform pairs", Json(Json::Object{{"x_min", 0}, {"x_max", 1}, {"y_min", 0},
                                                                   {"y_max", 1}, {"x_label", "u1"}, {"y_label", "u2"}}));
  TracedPlane normal = t.plane("normal pairs", Json(Json::Object{{"x_min", -3.5}, {"x_max", 3.5}, {"y_min", -3.5},
                                                                 {"y_max", 3.5}, {"x_label", "z0"}, {"y_label", "z1"}}));
  TracedArray histogram = t.array("histogram", std::vector<int>(12, 0));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  sample(static_cast<int>(input["pairs"].as_int()), prng, uniform, normal, histogram, t);
}

ALGOVIZ_TOPIC("mathematics/box-muller-transform", run)

}  // namespace
