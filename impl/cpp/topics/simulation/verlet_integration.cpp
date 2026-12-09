// Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//
// Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the current
// one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they are wanted,
// they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps the energy of a
// spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy every step. Because it
// works on positions, constraints are easy: move the particles back to where they should be, and the velocities
// follow.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Points = std::vector<std::pair<double, double>>;

Points zip(const std::vector<double>& xs, const std::vector<double>& ys) {
  Points points;
  for (std::size_t i = 0; i < xs.size(); i++) points.emplace_back(xs[i], ys[i]);
  return points;
}

// A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
// The energy is half the speed squared plus half the distance squared.
void oscillator(TracedPlane& plane, TracedPlot& chart, double x0, double y0, double vx0, double vy0, double dt,
                int steps) {
  double ex = x0;  // Euler keeps position and velocity
  double ey = y0;
  double evx = vx0;
  double evy = vy0;
  const int euler = plane.add(ex, ey, std::string("Euler"));
  plane.mark(euler, "active");
  plane.path("Euler path", {{ex, ey}}, false, "active");
  chart.add("Euler", 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
  double x = x0;  // Verlet keeps this position and the one before, found by a Taylor step back in time
  double y = y0;
  double px = x - vx0 * dt + 0.5 * -x * dt * dt;
  double py = y - vy0 * dt + 0.5 * -y * dt * dt;
  const int verlet = plane.add(x, y, std::string("Verlet"));
  plane.mark(verlet, "tree");
  plane.path("Verlet path", {{x, y}}, false, "tree");
  for (int step = 1; step <= steps; step++) {
    double ax = -ex;  // forward Euler: move with the old velocity, then update it with the old force
    double ay = -ey;
    ex = ex + evx * dt;
    ey = ey + evy * dt;
    evx = evx + ax * dt;
    evy = evy + ay * dt;
    plane.move(euler, ex, ey);
    plane.extend("Euler path", ex, ey);
    chart.add("Euler", step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
    ax = -x;  // Verlet
    ay = -y;
    const double nx = 2.0 * x - px + ax * dt * dt;
    const double ny = 2.0 * y - py + ay * dt * dt;
    const double vx = (nx - px) / (2.0 * dt);  // the velocity at the current position, from its neighbours in time
    const double vy = (ny - py) / (2.0 * dt);
    chart.add("Verlet", step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y));
    px = x;
    py = y;
    x = nx;
    y = ny;
    plane.move(verlet, x, y);
    plane.extend("Verlet path", x, y);
  }
}

// Acceleration of every particle: springs of rest length 0 to each neighbour, and gravity.
std::pair<std::vector<double>, std::vector<double>> chain_forces(const std::vector<double>& xs,
                                                                 const std::vector<double>& ys, double stiffness,
                                                                 double gravity) {
  const std::size_t n = xs.size();
  std::vector<double> ax(n, 0.0);
  std::vector<double> ay(n, -gravity);
  for (std::size_t i = 0; i + 1 < n; i++) {
    const double fx = stiffness * (xs[i + 1] - xs[i]);
    const double fy = stiffness * (ys[i + 1] - ys[i]);
    ax[i] += fx;
    ay[i] += fy;
    ax[i + 1] -= fx;
    ay[i + 1] -= fy;
  }
  return {ax, ay};
}

// Energy stored in the springs plus height energy of every particle.
double chain_potential(const std::vector<double>& xs, const std::vector<double>& ys, double stiffness,
                       double gravity) {
  double total = 0.0;
  for (std::size_t i = 0; i + 1 < xs.size(); i++) {
    const double dx = xs[i + 1] - xs[i];
    const double dy = ys[i + 1] - ys[i];
    total += 0.5 * stiffness * (dx * dx + dy * dy);
  }
  for (double y : ys) total += gravity * y;
  return total;
}

// A chain of springs pinned at both ends, released straight and level. Energy is measured with central
// differences, so it is the energy at the step before the newest positions.
void chain(TracedPlane& plane, TracedPlot& chart, int n, double spacing, double stiffness, double gravity, double dt,
           int steps, int show_every) {
  std::vector<double> xs;
  std::vector<double> ys(static_cast<std::size_t>(n), 0.0);
  for (int i = 0; i < n; i++) xs.push_back(i * spacing);
  std::vector<int> points;
  for (int i = 0; i < n; i++) points.push_back(plane.add(xs[i], ys[i]));
  plane.mark_all({points.front(), points.back()}, "pivot");
  plane.mark_all(std::vector<int>(points.begin() + 1, points.end() - 1), "done");
  plane.path("chain", zip(xs, ys));
  auto [ax, ay] = chain_forces(xs, ys, stiffness, gravity);
  std::vector<double> pxs = xs;  // released at rest: the previous positions are a Taylor step back in time
  std::vector<double> pys = ys;
  for (int i = 1; i < n - 1; i++) {
    pxs[i] = xs[i] - 0.5 * ax[i] * dt * dt;
    pys[i] = ys[i] - 0.5 * ay[i] * dt * dt;
  }
  for (int step = 1; step <= steps; step++) {
    std::tie(ax, ay) = chain_forces(xs, ys, stiffness, gravity);
    std::vector<double> nxs = xs;
    std::vector<double> nys = ys;
    double kinetic = 0.0;
    for (int i = 1; i < n - 1; i++) {  // the ends are pinned
      nxs[i] = 2.0 * xs[i] - pxs[i] + ax[i] * dt * dt;
      nys[i] = 2.0 * ys[i] - pys[i] + ay[i] * dt * dt;
      const double vx = (nxs[i] - pxs[i]) / (2.0 * dt);
      const double vy = (nys[i] - pys[i]) / (2.0 * dt);
      kinetic += 0.5 * (vx * vx + vy * vy);
    }
    if ((step - 1) % show_every == 0) {
      const double potential = chain_potential(xs, ys, stiffness, gravity);
      chart.add("kinetic", step - 1, kinetic);
      chart.add("potential", step - 1, potential);
      chart.add("total", step - 1, kinetic + potential);
    }
    pxs = std::move(xs);
    pys = std::move(ys);
    xs = std::move(nxs);
    ys = std::move(nys);
    if (step % show_every == 0 || step == steps) {
      for (int i = 1; i < n - 1; i++) plane.move(points[i], xs[i], ys[i]);
      plane.path("chain", zip(xs, ys));
    }
  }
}

// A rope of n particles pinned at its left end, released level. Each link should keep its length; after every
// Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
// square-root-free approximation of the correction).
void rope(TracedPlane& plane, TracedPlot& chart, Tracer& t, int n, double length, double gravity, double dt,
          int steps, int iterations, int show_every) {
  std::vector<double> xs;
  std::vector<double> ys(static_cast<std::size_t>(n), 0.0);
  for (int i = 0; i < n; i++) xs.push_back(i * length);
  std::vector<double> pxs = xs;  // released at rest
  std::vector<double> pys = ys;
  std::vector<int> points;
  for (int i = 0; i < n; i++) points.push_back(plane.add(xs[i], ys[i]));
  plane.mark(points[0], "pivot");
  plane.mark_all(std::vector<int>(points.begin() + 1, points.end()), "done");
  plane.path("rope", zip(xs, ys));
  double worst = 0.0;
  for (int step = 1; step <= steps; step++) {
    for (int i = 1; i < n; i++) {
      const double nx = 2.0 * xs[i] - pxs[i];
      const double ny = 2.0 * ys[i] - pys[i] - gravity * dt * dt;
      pxs[i] = xs[i];
      pys[i] = ys[i];
      xs[i] = nx;
      ys[i] = ny;
    }
    for (int k = 0; k < iterations; k++) {
      for (int i = 0; i < n - 1; i++) {
        const double dx = xs[i + 1] - xs[i];
        const double dy = ys[i + 1] - ys[i];
        // (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
        const double f = length * length / (dx * dx + dy * dy + length * length) - 0.5;
        if (i == 0) {  // the pinned end does not move; the other end takes the whole correction
          xs[i + 1] += 2.0 * f * dx;
          ys[i + 1] += 2.0 * f * dy;
        } else {
          xs[i] -= f * dx;
          ys[i] -= f * dy;
          xs[i + 1] += f * dx;
          ys[i + 1] += f * dy;
        }
      }
    }
    double stretch = 0.0;  // the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
    for (int i = 0; i < n - 1; i++) {
      const double dx = xs[i + 1] - xs[i];
      const double dy = ys[i + 1] - ys[i];
      const double s = (dx * dx + dy * dy - length * length) / (length * length);
      stretch = std::max({stretch, s, -s});
    }
    worst = std::max(worst, stretch);
    if (step % show_every == 0 || step == steps) {
      double kinetic = 0.0;
      double potential = 0.0;
      for (int i = 1; i < n; i++) {
        const double vx = (xs[i] - pxs[i]) / dt;  // Verlet's velocity: the last move over the time step
        const double vy = (ys[i] - pys[i]) / dt;
        kinetic += 0.5 * (vx * vx + vy * vy);
        potential += gravity * ys[i];
      }
      for (int i = 1; i < n; i++) plane.move(points[i], xs[i], ys[i]);
      plane.path("rope", zip(xs, ys));
      chart.add("kinetic", step, kinetic);
      chart.add("potential", step, potential);
      chart.add("total", step, kinetic + potential);
      t.set("worst stretch", worst);
    }
  }
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  const std::string system = input["system"].as_string();
  const double dt = input["dt"].as_double();
  t.set("dt", dt);
  if (system == "oscillator") {
    t.legend("active", "Forward Euler");
    t.legend("tree", "Verlet");
    plane.add(0.0, 0.0, std::string("anchor"), "diamond");
    TracedPlot chart = t.plot("energy", {"Verlet", "Euler"}, "step", "energy");
    oscillator(plane, chart, input["x"].as_double(), input["y"].as_double(), input["vx"].as_double(),
               input["vy"].as_double(), dt, static_cast<int>(input["steps"].as_int()));
    return;
  }
  t.legend("pivot", "Pinned");
  t.legend("done", "Particle");
  TracedPlot chart = t.plot("energy", {"kinetic", "potential", "total"}, "step", "energy");
  const int particles = static_cast<int>(input["particles"].as_int());
  const int steps = static_cast<int>(input["steps"].as_int());
  const int show_every = static_cast<int>(input["show_every"].as_int());
  if (system == "chain") {
    chain(plane, chart, particles, input["spacing"].as_double(), input["stiffness"].as_double(),
          input["gravity"].as_double(), dt, steps, show_every);
  } else {
    rope(plane, chart, t, particles, input["length"].as_double(), input["gravity"].as_double(), dt, steps,
         static_cast<int>(input["iterations"].as_int()), show_every);
  }
}

ALGOVIZ_TOPIC("simulation/verlet-integration", run)

}  // namespace
