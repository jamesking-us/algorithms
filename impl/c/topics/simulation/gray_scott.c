// The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.
//
// Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
// turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
// fast as V. With dt = 1, each step computes, from the old grid,
//
//     u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
//     v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)
//
// where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
// minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
// or nothing at all.
#include "algoviz/topic.h"

static const double SIDE = 0.2;
static const double CORNER = 0.05;
static const double DEAD = 0.01;  // below this everywhere, v has died out

// An n-by-n field, row by row.
typedef struct {
  double *a;
  int n;
} Field;

#define F(field, r, c) ((field)->a[(r) * (field)->n + (c)])

// How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted.
static double laplacian(const Field *a, int r, int c) {
  const int n = a->n;
  const int up = (r + n - 1) % n;
  const int down = (r + 1) % n;
  const int left = (c + n - 1) % n;
  const int right = (c + 1) % n;
  const double sides = F(a, up, c) + F(a, r, right) + F(a, down, c) + F(a, r, left);
  const double corners = F(a, up, left) + F(a, up, right) + F(a, down, right) + F(a, down, left);
  return SIDE * sides + CORNER * corners - F(a, r, c);
}

// One time step for every cell at once, into new_u and new_v.
static void step(const Field *u, const Field *v, double feed, double kill, double du, double dv, Field *new_u,
                 Field *new_v) {
  const int n = u->n;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      const double a = F(u, r, c);
      const double b = F(v, r, c);
      const double reaction = a * b * b;
      F(new_u, r, c) = a + (du * laplacian(u, r, c) - reaction + feed * (1.0 - a));
      F(new_v, r, c) = b + (dv * laplacian(v, r, c) + reaction - (feed + kill) * b);
    }
  }
}

// The sum over all cells, in reading order.
static double total(const Field *a) {
  double s = 0.0;
  for (int k = 0; k < a->n * a->n; k++) s += a->a[k];
  return s;
}

// The largest value in any cell.
static double largest(const Field *a) {
  double m = a->a[0];
  for (int k = 0; k < a->n * a->n; k++) {
    if (a->a[k] > m) m = a->a[k];
  }
  return m;
}

static double field_v(void *context, double x, double y) {
  const Field *v = context;
  return F(v, v->n - 1 - (int)y, (int)x);
}

// Colour the plane with v (row 0 of the grid along the top) and chart its average.
static void show(AvPlane *plane, AvPlot *chart, AvTracer *t, Field *v, int steps) {
  const int n = v->n;
  av_set(t, "step", av_int(steps));
  av_plane_field(plane, n, n, field_v, v, false);
  av_plot_add(chart, "average v", steps, total(v) / (n * n));
}

// Run `steps` steps, showing the grid every `show_every` of them, and stop early if v dies out. Returns v.
static Field gray_scott(AvPlane *plane, AvPlot *chart, AvTracer *t, Field u, Field v, double feed, double kill,
                        double du, double dv, int steps, int show_every) {
  const int n = u.n;
  Field next_u = {AV_NEW(double, n * n), n};
  Field next_v = {AV_NEW(double, n * n), n};
  show(plane, chart, t, &v, 0);
  for (int s = 1; s <= steps; s++) {
    step(&u, &v, feed, kill, du, dv, &next_u, &next_v);
    const Field old_u = u;
    const Field old_v = v;
    u = next_u;
    v = next_v;
    next_u = old_u;
    next_v = old_v;
    if (s % show_every == 0 || s == steps) {
      show(plane, chart, t, &v, s);
      if (largest(&v) < DEAD) {
        av_note(t, "v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.");
        break;
      }
    }
  }
  return v;
}

static void run(const AvJson *input, AvTracer *t) {
  const int n = (int)av_get_int(input, "size");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Field u = {AV_NEW(double, n * n), n};
  Field v = {AV_NEW(double, n * n), n};
  for (int k = 0; k < n * n; k++) u.a[k] = 1.0;
  const int drops = (int)av_get_int(input, "drops");
  for (int k = 0; k < drops; k++) {
    const int top = av_prng_next_int(&prng, n);
    const int left = av_prng_next_int(&prng, n);
    for (int r = top; r < top + 3; r++) {
      for (int c = left; c < left + 3; c++) {
        F(&u, r % n, c % n) = 0.5;
        F(&v, r % n, c % n) = 0.5;
      }
    }
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(n - 1));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(n - 1));
  AvPlane *plane = av_plane(t, "v", spec);
  const char *series[] = {"average v"};
  AvPlot *chart = av_plot(t, "reaction", series, 1, "step", "v");
  const double feed = av_get_real(input, "feed");
  const double kill = av_get_real(input, "kill");
  av_set(t, "F", av_real(feed));
  av_set(t, "k", av_real(kill));
  gray_scott(plane, chart, t, u, v, feed, kill, av_get_real(input, "du"), av_get_real(input, "dv"),
             (int)av_get_int(input, "steps"), (int)av_get_int(input, "show_every"));
}

ALGOVIZ_TOPIC("simulation/gray-scott", run);
