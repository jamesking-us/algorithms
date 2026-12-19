// Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//
// Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
// near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
// Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
// warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴: a long valley along x whose walls
// (the dy⁴ term) get steeper the further out you are.
struct Surface {
  double cx, cy, a, b, q;

  explicit Surface(const Json& spec)
      : cx(spec[0].as_double()),
        cy(spec[1].as_double()),
        a(spec[2].as_double()),
        b(spec[3].as_double()),
        q(spec[4].as_double()) {}

  // The function to minimise. Lower is better.
  double value(double x, double y) const {
    const double dx = x - cx;
    const double dy = y - cy;
    return a * dx * dx + b * dy * dy + q * dy * dy * dy * dy;
  }

  // The slope at a position: how fast the value rises along x and along y.
  std::pair<double, double> gradient(double x, double y) const {
    const double dx = x - cx;
    const double dy = y - cy;
    return {2.0 * a * dx, 2.0 * b * dy + 4.0 * q * dy * dy * dy};
  }
};

// The trail of each schedule is drawn in the colour its line has on the charts.
const char* const TRAIL_COLOURS[4] = {"tree", "active", "done", "pivot"};

// The learning rate a schedule gives at a step (steps are numbered from 1).
double rate_at(const std::string& schedule, int step, int steps, double peak, int warmup) {
  if (schedule == "constant") return peak;
  if (schedule == "step decay") {
    // Cut to 30% at one third of the run and again at two thirds.
    if (3 * step > 2 * steps) return peak * 0.09;
    if (3 * step > steps) return peak * 0.3;
    return peak;
  }
  if (step <= warmup) return peak * step / warmup;  // climbing in equal steps to the peak
  if (schedule == "warm-up") return peak;
  // "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
  const double progress = static_cast<double>(step - warmup) / (steps - warmup);
  return peak * 0.5 * (1.0 + fmath::cos(fmath::PI * progress));
}

// Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
// a peak, and every `every`-th step of a slope. That is enough to draw each schedule's true shape.
bool is_drawn(const std::string& schedule, int step, int steps, double peak, int warmup, int every) {
  if (step == 1 || step == steps) return true;
  const double here = rate_at(schedule, step, steps, peak, warmup);
  const double before = rate_at(schedule, step - 1, steps, peak, warmup);
  const double after = rate_at(schedule, step + 1, steps, peak, warmup);
  if (here == before && here == after) return false;
  if (here == before || here == after) return true;
  if (here > before && here > after) return true;
  return step % every == 0;
}

double clamp(double value, double low, double high) { return value < low ? low : value > high ? high : value; }

// One run of gradient descent with momentum.
struct Walker {
  double x;
  double y;
  double vx = 0.0;
  double vy = 0.0;
  double momentum;

  Walker(double start_x, double start_y, double keep) : x(start_x), y(start_y), momentum(keep) {}

  void step(double gx, double gy, double rate, const TracedPlane& plane) {
    vx = momentum * vx - rate * gx;
    vy = momentum * vy - rate * gy;
    // A step that would leave the map stops at its edge.
    x = clamp(x + vx, plane.x_min(), plane.x_max());
    y = clamp(y + vy, plane.y_min(), plane.y_max());
  }
};

// A value in thousandths, rounded, so that small values can be read.
int per_mille(double x) { return static_cast<int>(x * 1000.0 + 0.5); }

std::string joined(const std::vector<std::string>& names) {
  std::string text;
  for (const std::string& name : names) {
    if (!text.empty()) text += ", ";
    text += name;
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  const Surface surface(input["surface"]);
  std::vector<std::string> schedules;
  for (const Json& name : input["schedules"].as_array()) schedules.push_back(name.as_string());
  const int steps = static_cast<int>(input["steps"].as_int());
  const double peak = input["peak"].as_double();
  const int warmup = static_cast<int>(input["warmup"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double noise_size = input["noise"].as_double();
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  // The same noise for every schedule: one pair of numbers per step.
  std::vector<std::pair<double, double>> noise;
  for (int n = 0; n < steps; n++) {
    const double nx = prng.next_gaussian();
    const double ny = prng.next_gaussian();
    noise.emplace_back(noise_size * nx, noise_size * ny);
  }

  TracedPlane plane = t.plane("valley", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return surface.value(x, y); });
  TracedPlot rates = t.plot("rate", schedules, "step", "learning rate");
  t.set("peak rate", peak);
  // What each schedule will do to the rate, drawn in full before any walk starts.
  for (const std::string& name : schedules) {
    for (int step = 1; step <= steps; step++) {
      if (is_drawn(name, step, steps, peak, warmup, every)) {
        rates.add(name, step, rate_at(name, step, steps, peak, warmup));
      }
    }
  }
  TracedPlot chart = t.plot("value", schedules, "step", "value");

  const std::size_t count = schedules.size();
  const double start_x = input["start"][0].as_double();
  const double start_y = input["start"][1].as_double();
  std::vector<Walker> walkers;
  std::vector<int> points;
  for (std::size_t k = 0; k < count; k++) {
    const Walker walker(start_x, start_y, input["momentum"].as_double());
    const int point = plane.add(walker.x, walker.y, schedules[k]);
    plane.group(point, static_cast<int>(k));
    plane.path(schedules[k], {{walker.x, walker.y}}, false, TRAIL_COLOURS[k % 4]);
    chart.add(schedules[k], 0, surface.value(walker.x, walker.y));
    walkers.push_back(walker);
    points.push_back(point);
  }

  const int tail = steps >= 5 ? steps / 5 : 1;  // the last fifth of the run, where a good schedule has settled
  std::vector<double> tail_total(count, 0.0);
  std::vector<double> worst(count, 0.0);  // the highest value each run reaches after the start
  for (int step = 1; step <= steps; step++) {
    const bool shown = step % every == 0 || step == steps;
    if (shown) t.set("step", step);
    for (std::size_t k = 0; k < count; k++) {
      Walker& walker = walkers[k];
      const double rate = rate_at(schedules[k], step, steps, peak, warmup);
      const auto [gx, gy] = surface.gradient(walker.x, walker.y);
      const auto& [noise_x, noise_y] = noise[static_cast<std::size_t>(step) - 1];
      walker.step(gx + noise_x, gy + noise_y, rate, plane);
      const double height = surface.value(walker.x, walker.y);
      if (height > worst[k]) worst[k] = height;
      if (step > steps - tail) tail_total[k] += height;
      if (shown) {
        plane.move(points[k], walker.x, walker.y);
        plane.extend(schedules[k], walker.x, walker.y);
        chart.add(schedules[k], step, height);
      }
    }
  }

  const double start_height = surface.value(start_x, start_y);
  for (std::size_t k = 0; k < count; k++) {
    t.set(schedules[k] + ": highest value x 1000", per_mille(worst[k]));
    t.set(schedules[k] + ": mean value at the end x 1000", per_mille(tail_total[k] / tail));
  }
  // A run is "thrown" if it ever climbs to more than twice the value it started at.
  std::vector<std::string> threw;
  std::vector<std::string> kept;
  bool explained = true;  // whether every thrown run started at the peak rate and every other run started below it
  for (std::size_t k = 0; k < count; k++) {
    const bool at_peak = rate_at(schedules[k], 1, steps, peak, warmup) == peak;
    if (worst[k] > 2.0 * start_height) {
      threw.push_back(schedules[k]);
      explained = explained && at_peak;
    } else {
      kept.push_back(schedules[k]);
      explained = explained && !at_peak;
    }
  }
  if (!threw.empty() && !kept.empty() && explained) {
    t.note("Starting at the peak rate, the first steps overshoot the steep walls (" + joined(threw) +
           "); starting small, they do not (" + joined(kept) + ")");
  } else if (!threw.empty() && !kept.empty()) {
    t.note("Thrown to more than twice the starting value: " + joined(threw) + ". Not thrown: " + joined(kept));
  } else if (!threw.empty()) {
    t.note("Every run here is thrown to more than twice its starting value");
  } else {
    t.note("No run is thrown above twice its starting value");
  }
  std::size_t best = 0;
  for (std::size_t k = 0; k < count; k++) {
    if (tail_total[k] < tail_total[best]) best = k;
  }
  if (count > 1) {
    t.note("Over the last " + std::to_string(tail) + " steps, " + schedules[best] + " stays lowest: " +
           std::to_string(per_mille(tail_total[best] / tail)) + " thousandths on average");
  }
}

ALGOVIZ_TOPIC("optimization/learning-rate-schedule", run)

}  // namespace
