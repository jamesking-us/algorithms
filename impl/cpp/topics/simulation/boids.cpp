// Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//
// Separation: move away from neighbours that are too close. Alignment: match the neighbours'
// average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
// its new velocity from the flock as it was, then all of them move at once. The box wraps around:
// a boid that leaves on one side comes back on the other.
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double TAU = 6.283185307179586;

// The shorter way across a box that wraps around: a difference between -size/2 and size/2.
double wrapped(double d, double size) {
  if (d > size / 2.0) {
    return d - size;
  }
  if (d < -size / 2.0) {
    return d + size;
  }
  return d;
}

// A coordinate that has left the box, brought back in on the other side.
double inside(double p, double low, double high) {
  if (p >= high) {
    return p - (high - low);
  }
  if (p < low) {
    return p + (high - low);
  }
  return p;
}

struct Weights {
  double separation;
  double alignment;
  double cohesion;
};

struct Steering {
  double vx;
  double vy;
  std::vector<int> neighbours;
};

class Flock {
 public:
  std::vector<double> x, y, vx, vy;
  std::vector<int> points;
  double speed, width, height;

  // `count` boids at random places, flying in random directions.
  Flock(TracedPlane& plane, int count, double speed, Prng& prng)
      : speed(speed), width(plane.x_max() - plane.x_min()), height(plane.y_max() - plane.y_min()) {
    for (int k = 0; k < count; k++) {
      const double px = plane.x_min() + prng.next_double() * width;
      const double py = plane.y_min() + prng.next_double() * height;
      const double pvx = (2.0 * prng.next_double() - 1.0) * speed;
      const double pvy = (2.0 * prng.next_double() - 1.0) * speed;
      x.push_back(px);
      y.push_back(py);
      vx.push_back(pvx);
      vy.push_back(pvy);
      points.push_back(plane.add(px, py));
    }
  }

  int size() const { return static_cast<int>(x.size()); }

  // The new velocity of boid i, from the boids within `sight`. Also returns those neighbours.
  Steering steer(int i, double sight, double personal, const Weights& weights) const {
    std::vector<int> neighbours;
    double away_x = 0.0, away_y = 0.0;      // pushes away from boids closer than `personal`
    double toward_x = 0.0, toward_y = 0.0;  // the sum of the offsets to the neighbours
    double heading_x = 0.0, heading_y = 0.0;  // the sum of the neighbours' velocities
    for (int j = 0; j < size(); j++) {
      if (j == i) {
        continue;
      }
      const double dx = wrapped(x[j] - x[i], width);
      const double dy = wrapped(y[j] - y[i], height);
      const double d2 = dx * dx + dy * dy;  // squared distances: no square root needed to compare them
      if (d2 < sight * sight) {
        neighbours.push_back(j);
        toward_x += dx;
        toward_y += dy;
        heading_x += vx[j];
        heading_y += vy[j];
        if (d2 < personal * personal) {
          away_x -= dx;
          away_y -= dy;
        }
      }
    }
    double new_vx = vx[i] + weights.separation * away_x;
    double new_vy = vy[i] + weights.separation * away_y;
    if (!neighbours.empty()) {
      const double count = static_cast<double>(neighbours.size());
      new_vx += weights.alignment * (heading_x / count - vx[i]) + weights.cohesion * (toward_x / count);
      new_vy += weights.alignment * (heading_y / count - vy[i]) + weights.cohesion * (toward_y / count);
    }
    return {new_vx, new_vy, neighbours};
  }

  // Keep the direction, at cruising speed: boids turn, but neither stop nor race.
  std::pair<double, double> cruise(double new_vx, double new_vy) const {
    const double speed2 = new_vx * new_vx + new_vy * new_vy;
    if (speed2 == 0.0) {
      return {new_vx, new_vy};
    }
    const double scale = speed / std::sqrt(speed2);
    return {new_vx * scale, new_vy * scale};
  }

  // How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1.
  double order() const {
    double sum_x = 0.0, sum_y = 0.0, total = 0.0;
    for (int i = 0; i < size(); i++) {
      sum_x += vx[i];
      sum_y += vy[i];
      total += std::sqrt(vx[i] * vx[i] + vy[i] * vy[i]);
    }
    return total > 0.0 ? std::sqrt(sum_x * sum_x + sum_y * sum_y) / total : 0.0;
  }
};

// A hunter that flies straight across the box. Boids within `fear` of it flee.
struct Predator {
  double x, y, vx, vy, fear, flee;
};

// Sixteen points round a circle, to show how far a boid can see.
std::vector<std::pair<double, double>> sight_circle(double x, double y, double radius) {
  std::vector<std::pair<double, double>> out;
  for (int k = 0; k < 16; k++) {
    out.emplace_back(x + radius * fmath::cos(TAU * k / 16), y + radius * fmath::sin(TAU * k / 16));
  }
  return out;
}

// Run the flock for `frames` frames. Boid 0 is highlighted, with the neighbours it can see.
void boids(TracedPlane& plane, TracedPlot& chart, Tracer& t, Flock& flock, int frames, double sight, double personal,
           const Weights& weights, std::optional<Predator> predator) {
  plane.mark(flock.points[0], "active");
  std::vector<int> seen;
  const int hunter = predator ? plane.add(predator->x, predator->y, "predator", "diamond") : -1;
  plane.path("sight", sight_circle(flock.x[0], flock.y[0], sight), true, "active");
  chart.add("order", 0, flock.order());
  for (int frame = 1; frame <= frames; frame++) {
    t.set("frame", frame);
    std::vector<double> new_vx, new_vy;
    for (int i = 0; i < flock.size(); i++) {
      Steering s = flock.steer(i, sight, personal, weights);
      if (predator) {
        const double dx = wrapped(predator->x - flock.x[i], flock.width);
        const double dy = wrapped(predator->y - flock.y[i], flock.height);
        if (dx * dx + dy * dy < predator->fear * predator->fear) {
          s.vx -= predator->flee * dx;  // flee: steer straight away from the predator
          s.vy -= predator->flee * dy;
        }
      }
      const auto [vx, vy] = flock.cruise(s.vx, s.vy);
      new_vx.push_back(vx);
      new_vy.push_back(vy);
      if (i == 0 && (!seen.empty() || !s.neighbours.empty())) {
        plane.mark_all(seen, "idle");
        seen.clear();
        for (int j : s.neighbours) {
          seen.push_back(flock.points[j]);
        }
        plane.mark_all(seen, "frontier");
      }
    }
    // Every boid has decided; now they all move.
    for (int i = 0; i < flock.size(); i++) {
      flock.vx[i] = new_vx[i];
      flock.vy[i] = new_vy[i];
      flock.x[i] = inside(flock.x[i] + flock.vx[i], plane.x_min(), plane.x_max());
      flock.y[i] = inside(flock.y[i] + flock.vy[i], plane.y_min(), plane.y_max());
      plane.move(flock.points[i], flock.x[i], flock.y[i]);
    }
    plane.path("sight", sight_circle(flock.x[0], flock.y[0], sight), true, "active");
    if (predator) {
      predator->x = inside(predator->x + predator->vx, plane.x_min(), plane.x_max());
      predator->y = inside(predator->y + predator->vy, plane.y_min(), plane.y_max());
      plane.move(hunter, predator->x, predator->y);
    }
    chart.add("order", frame, flock.order());
  }
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("box", input["plane"]);
  TracedPlot chart = t.plot("alignment", {"order"}, "frame", "order, 0 to 1");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Flock flock(plane, static_cast<int>(input["boids"].as_int()), input["speed"].as_double(), prng);
  const Weights weights{input["separation"].as_double(), input["alignment"].as_double(), input["cohesion"].as_double()};
  std::optional<Predator> predator;
  if (input.contains("predator")) {
    const Json& spec = input["predator"];
    predator = Predator{spec["at"][0].as_double(),       spec["at"][1].as_double(), spec["velocity"][0].as_double(),
                        spec["velocity"][1].as_double(), spec["fear"].as_double(),  spec["flee"].as_double()};
  }
  boids(plane, chart, t, flock, static_cast<int>(input["frames"].as_int()), input["sight"].as_double(),
        input["personal"].as_double(), weights, predator);
}

ALGOVIZ_TOPIC("simulation/boids", run)

}  // namespace
