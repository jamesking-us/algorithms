// Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//
// Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the current
// one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they are wanted,
// they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps the energy of a
// spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy every step. Because it
// works on positions, constraints are easy: move the particles back to where they should be, and the velocities
// follow.
#include "algoviz/topic.h"

// The points (xs[i], ys[i]) as 2n numbers x0, y0, x1, y1, ...
static const double *zip(const double *xs, const double *ys, int n) {
  double *points = AV_NEW(double, 2 * n);
  for (int i = 0; i < n; i++) {
    points[2 * i] = xs[i];
    points[2 * i + 1] = ys[i];
  }
  return points;
}

// A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
// The energy is half the speed squared plus half the distance squared.
static void oscillator(AvPlane *plane, AvPlot *chart, double x0, double y0, double vx0, double vy0, double dt,
                       int steps) {
  double ex = x0;  // Euler keeps position and velocity
  double ey = y0;
  double evx = vx0;
  double evy = vy0;
  const int euler = av_plane_add_labelled(plane, ex, ey, "Euler", "dot");
  av_plane_mark(plane, euler, "active");
  const double euler_start[2] = {ex, ey};
  av_plane_path(plane, "Euler path", euler_start, 1, false, "active");
  av_plot_add(chart, "Euler", 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
  double x = x0;  // Verlet keeps this position and the one before, found by a Taylor step back in time
  double y = y0;
  double px = x - vx0 * dt + 0.5 * -x * dt * dt;
  double py = y - vy0 * dt + 0.5 * -y * dt * dt;
  const int verlet = av_plane_add_labelled(plane, x, y, "Verlet", "dot");
  av_plane_mark(plane, verlet, "tree");
  const double verlet_start[2] = {x, y};
  av_plane_path(plane, "Verlet path", verlet_start, 1, false, "tree");
  for (int step = 1; step <= steps; step++) {
    double ax = -ex;  // forward Euler: move with the old velocity, then update it with the old force
    double ay = -ey;
    ex = ex + evx * dt;
    ey = ey + evy * dt;
    evx = evx + ax * dt;
    evy = evy + ay * dt;
    av_plane_move(plane, euler, ex, ey);
    av_plane_extend(plane, "Euler path", ex, ey);
    av_plot_add(chart, "Euler", step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
    ax = -x;  // Verlet
    ay = -y;
    const double nx = 2.0 * x - px + ax * dt * dt;
    const double ny = 2.0 * y - py + ay * dt * dt;
    const double vx = (nx - px) / (2.0 * dt);  // the velocity at the current position, from its neighbours in time
    const double vy = (ny - py) / (2.0 * dt);
    av_plot_add(chart, "Verlet", step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y));
    px = x;
    py = y;
    x = nx;
    y = ny;
    av_plane_move(plane, verlet, x, y);
    av_plane_extend(plane, "Verlet path", x, y);
  }
}

// Acceleration of every particle: springs of rest length 0 to each neighbour, and gravity.
static void chain_forces(const double *xs, const double *ys, int n, double stiffness, double gravity, double *ax,
                         double *ay) {
  for (int i = 0; i < n; i++) {
    ax[i] = 0.0;
    ay[i] = -gravity;
  }
  for (int i = 0; i + 1 < n; i++) {
    const double fx = stiffness * (xs[i + 1] - xs[i]);
    const double fy = stiffness * (ys[i + 1] - ys[i]);
    ax[i] += fx;
    ay[i] += fy;
    ax[i + 1] -= fx;
    ay[i + 1] -= fy;
  }
}

// Energy stored in the springs plus height energy of every particle.
static double chain_potential(const double *xs, const double *ys, int n, double stiffness, double gravity) {
  double total = 0.0;
  for (int i = 0; i + 1 < n; i++) {
    const double dx = xs[i + 1] - xs[i];
    const double dy = ys[i + 1] - ys[i];
    total += 0.5 * stiffness * (dx * dx + dy * dy);
  }
  for (int i = 0; i < n; i++) total += gravity * ys[i];
  return total;
}

static double *copy_reals(const double *values, int n) {
  double *out = AV_NEW(double, n);
  memcpy(out, values, sizeof(double) * (size_t)n);
  return out;
}

// A chain of springs pinned at both ends, released straight and level. Energy is measured with central
// differences, so it is the energy at the step before the newest positions.
static void chain(AvPlane *plane, AvPlot *chart, int n, double spacing, double stiffness, double gravity, double dt,
                  int steps, int show_every) {
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) xs[i] = i * spacing;
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) points[i] = av_plane_add(plane, xs[i], ys[i]);
  const int ends[2] = {points[0], points[n - 1]};
  av_plane_mark_all(plane, ends, 2, "pivot");
  av_plane_mark_all(plane, points + 1, n - 2, "done");
  av_plane_path(plane, "chain", zip(xs, ys, n), n, false, NULL);
  double *ax = AV_NEW(double, n);
  double *ay = AV_NEW(double, n);
  chain_forces(xs, ys, n, stiffness, gravity, ax, ay);
  double *pxs = copy_reals(xs, n);  // released at rest: the previous positions are a Taylor step back in time
  double *pys = copy_reals(ys, n);
  for (int i = 1; i < n - 1; i++) {
    pxs[i] = xs[i] - 0.5 * ax[i] * dt * dt;
    pys[i] = ys[i] - 0.5 * ay[i] * dt * dt;
  }
  double *nxs = AV_NEW(double, n);
  double *nys = AV_NEW(double, n);
  for (int step = 1; step <= steps; step++) {
    chain_forces(xs, ys, n, stiffness, gravity, ax, ay);
    memcpy(nxs, xs, sizeof(double) * (size_t)n);
    memcpy(nys, ys, sizeof(double) * (size_t)n);
    double kinetic = 0.0;
    for (int i = 1; i < n - 1; i++) {  // the ends are pinned
      nxs[i] = 2.0 * xs[i] - pxs[i] + ax[i] * dt * dt;
      nys[i] = 2.0 * ys[i] - pys[i] + ay[i] * dt * dt;
      const double vx = (nxs[i] - pxs[i]) / (2.0 * dt);
      const double vy = (nys[i] - pys[i]) / (2.0 * dt);
      kinetic += 0.5 * (vx * vx + vy * vy);
    }
    if ((step - 1) % show_every == 0) {
      const double potential = chain_potential(xs, ys, n, stiffness, gravity);
      av_plot_add(chart, "kinetic", step - 1, kinetic);
      av_plot_add(chart, "potential", step - 1, potential);
      av_plot_add(chart, "total", step - 1, kinetic + potential);
    }
    // rotate the buffers: previous <- current <- next
    double *old_x = pxs;
    double *old_y = pys;
    pxs = xs;
    pys = ys;
    xs = nxs;
    ys = nys;
    nxs = old_x;
    nys = old_y;
    if (step % show_every == 0 || step == steps) {
      for (int i = 1; i < n - 1; i++) av_plane_move(plane, points[i], xs[i], ys[i]);
      av_plane_path(plane, "chain", zip(xs, ys, n), n, false, NULL);
    }
  }
}

// A rope of n particles pinned at its left end, released level. Each link should keep its length; after every
// Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
// square-root-free approximation of the correction).
static void rope(AvPlane *plane, AvPlot *chart, AvTracer *t, int n, double length, double gravity, double dt,
                 int steps, int iterations, int show_every) {
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) xs[i] = i * length;
  double *pxs = copy_reals(xs, n);  // released at rest
  double *pys = copy_reals(ys, n);
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) points[i] = av_plane_add(plane, xs[i], ys[i]);
  av_plane_mark(plane, points[0], "pivot");
  av_plane_mark_all(plane, points + 1, n - 1, "done");
  av_plane_path(plane, "rope", zip(xs, ys, n), n, false, NULL);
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
      if (stretch < s) stretch = s;
      if (stretch < -s) stretch = -s;
    }
    if (worst < stretch) worst = stretch;
    if (step % show_every == 0 || step == steps) {
      double kinetic = 0.0;
      double potential = 0.0;
      for (int i = 1; i < n; i++) {
        const double vx = (xs[i] - pxs[i]) / dt;  // Verlet's velocity: the last move over the time step
        const double vy = (ys[i] - pys[i]) / dt;
        kinetic += 0.5 * (vx * vx + vy * vy);
        potential += gravity * ys[i];
      }
      for (int i = 1; i < n; i++) av_plane_move(plane, points[i], xs[i], ys[i]);
      av_plane_path(plane, "rope", zip(xs, ys, n), n, false, NULL);
      av_plot_add(chart, "kinetic", step, kinetic);
      av_plot_add(chart, "potential", step, potential);
      av_plot_add(chart, "total", step, kinetic + potential);
      av_set(t, "worst stretch", av_real(worst));
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const char *system = av_get_str(input, "system");
  const double dt = av_get_real(input, "dt");
  av_set(t, "dt", av_real(dt));
  if (strcmp(system, "oscillator") == 0) {
    av_legend(t, "active", "Forward Euler");
    av_legend(t, "tree", "Verlet");
    av_plane_add_labelled(plane, 0.0, 0.0, "anchor", "diamond");
    const char *series[] = {"Verlet", "Euler"};
    AvPlot *chart = av_plot(t, "energy", series, 2, "step", "energy");
    oscillator(plane, chart, av_get_real(input, "x"), av_get_real(input, "y"), av_get_real(input, "vx"),
               av_get_real(input, "vy"), dt, (int)av_get_int(input, "steps"));
    return;
  }
  av_legend(t, "pivot", "Pinned");
  av_legend(t, "done", "Particle");
  const char *series[] = {"kinetic", "potential", "total"};
  AvPlot *chart = av_plot(t, "energy", series, 3, "step", "energy");
  const int particles = (int)av_get_int(input, "particles");
  const int steps = (int)av_get_int(input, "steps");
  const int show_every = (int)av_get_int(input, "show_every");
  if (strcmp(system, "chain") == 0) {
    chain(plane, chart, particles, av_get_real(input, "spacing"), av_get_real(input, "stiffness"),
          av_get_real(input, "gravity"), dt, steps, show_every);
  } else {
    rope(plane, chart, t, particles, av_get_real(input, "length"), av_get_real(input, "gravity"), dt, steps,
         (int)av_get_int(input, "iterations"), show_every);
  }
}

ALGOVIZ_TOPIC("simulation/verlet-integration", run);
