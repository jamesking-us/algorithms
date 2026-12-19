// The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//
// With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
// y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
// feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
// (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
// V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
// Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
// spirals outwards.
#include "algoviz/topic.h"

// The four rates of the Lotka-Volterra equations.
typedef struct {
  double alpha, beta, gamma, delta;
} Model;

typedef struct {
  double x;
  double y;
} Pair;

// (x', y'): how fast prey and predators change.
static Pair slope(const Model *f, double x, double y) {
  return (Pair){f->alpha * x - f->beta * x * y, f->delta * x * y - f->gamma * y};
}

// V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit.
static double conserved(const Model *f, double x, double y) {
  return f->delta * x - f->gamma * av_log(x) + f->beta * y - f->alpha * av_log(y);
}

// One step along a weighted average of the slopes at the start, twice at the middle and at the end.
static Pair rk4_step(const Model *f, double x, double y, double h) {
  const Pair k1 = slope(f, x, y);
  const Pair k2 = slope(f, x + h / 2.0 * k1.x, y + h / 2.0 * k1.y);
  const Pair k3 = slope(f, x + h / 2.0 * k2.x, y + h / 2.0 * k2.y);
  const Pair k4 = slope(f, x + h * k3.x, y + h * k3.y);
  return (Pair){x + h / 6.0 * (k1.x + 2.0 * k2.x + 2.0 * k3.x + k4.x), y + h / 6.0 * (k1.y + 2.0 * k2.y + 2.0 * k3.y + k4.y)};
}

// Show V, which is only defined while both populations are positive.
static void show_conserved(AvTracer *t, const char *name, const Model *f, double x, double y) {
  if (x > 0.0 && y > 0.0) {
    av_set(t, name, av_real(conserved(f, x, y)));
  }
}

// One step along the slope at the start.
static Pair euler_step(const Model *f, double x, double y, double h) {
  const Pair k = slope(f, x, y);
  return (Pair){x + h * k.x, y + h * k.y};
}

// Take `steps` steps of size h from (x, y), drawing the populations over time and the orbit in the phase plane.
// With `euler`, also follow Euler's method from the same start. Returns where RK4 ends.
static Pair simulate(const Model *f, double x, double y, double h, int steps, bool euler, AvPlane *plane,
                     AvPlot *chart, AvTracer *t) {
  const int now = av_plane_add_labelled(plane, x, y, "now", "dot");
  const double start[2] = {x, y};
  av_plane_path(plane, "RK4 orbit", start, 1, false, "path");
  av_plot_add(chart, "prey", 0, x);
  av_plot_add(chart, "predators", 0, y);
  show_conserved(t, "V (RK4)", f, x, y);
  double ex = x;
  double ey = y;
  if (euler) {
    const double euler_start[2] = {ex, ey};
    av_plane_path(plane, "Euler orbit", euler_start, 1, false, "pivot");
  }
  for (int step = 1; step <= steps; step++) {
    const Pair next = rk4_step(f, x, y, h);
    x = next.x;
    y = next.y;
    av_plane_extend(plane, "RK4 orbit", x, y);
    av_plane_move(plane, now, x, y);
    av_plot_add(chart, "prey", step * h, x);
    av_plot_add(chart, "predators", step * h, y);
    show_conserved(t, "V (RK4)", f, x, y);
    if (euler) {
      const Pair e = euler_step(f, ex, ey, h);
      ex = e.x;
      ey = e.y;
      av_plane_extend(plane, "Euler orbit", ex, ey);
      show_conserved(t, "V (Euler)", f, ex, ey);
    }
  }
  return (Pair){x, y};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "RK4 orbit");
  av_legend(t, "pivot", "Euler orbit");
  const Model f = {av_get_real(input, "alpha"), av_get_real(input, "beta"), av_get_real(input, "gamma"),
                   av_get_real(input, "delta")};
  AvPlane *plane = av_plane(t, "phase plane", av_get(input, "plane"));
  av_plane_add_labelled(plane, f.gamma / f.delta, f.alpha / f.beta, "equilibrium", "diamond");
  const char *series[] = {"prey", "predators"};
  AvPlot *chart = av_plot(t, "populations", series, 2, "time", "population");
  const double h = av_get_real(input, "step");
  av_set(t, "h", av_real(h));
  simulate(&f, av_get_real(input, "prey"), av_get_real(input, "predators"), h, (int)av_get_int(input, "steps"),
           av_get_bool(input, "euler"), plane, chart, t);
}

ALGOVIZ_TOPIC("simulation/predator-prey", run);
