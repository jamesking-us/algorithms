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
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double SIDE = 0.2;
constexpr double CORNER = 0.05;
constexpr double DEAD = 0.01;  // below this everywhere, v has died out

using Field = std::vector<std::vector<double>>;

// How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted.
double laplacian(const Field& a, int r, int c) {
  const int n = static_cast<int>(a.size());
  const int up = (r + n - 1) % n;
  const int down = (r + 1) % n;
  const int left = (c + n - 1) % n;
  const int right = (c + 1) % n;
  const double sides = a[up][c] + a[r][right] + a[down][c] + a[r][left];
  const double corners = a[up][left] + a[up][right] + a[down][right] + a[down][left];
  return SIDE * sides + CORNER * corners - a[r][c];
}

// One time step for every cell at once. Returns the new u and v.
std::pair<Field, Field> step(const Field& u, const Field& v, double feed, double kill, double du, double dv) {
  const int n = static_cast<int>(u.size());
  Field new_u(static_cast<std::size_t>(n), std::vector<double>(static_cast<std::size_t>(n), 0.0));
  Field new_v = new_u;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      const double a = u[r][c];
      const double b = v[r][c];
      const double reaction = a * b * b;
      new_u[r][c] = a + (du * laplacian(u, r, c) - reaction + feed * (1.0 - a));
      new_v[r][c] = b + (dv * laplacian(v, r, c) + reaction - (feed + kill) * b);
    }
  }
  return {new_u, new_v};
}

// The sum over all cells, in reading order.
double total(const Field& a) {
  double s = 0.0;
  for (const auto& row : a) {
    for (double x : row) s += x;
  }
  return s;
}

// The largest value in any cell.
double largest(const Field& a) {
  double m = a[0][0];
  for (const auto& row : a) {
    for (double x : row) {
      if (x > m) m = x;
    }
  }
  return m;
}

// Colour the plane with v (row 0 of the grid along the top) and chart its average.
void show(TracedPlane& plane, TracedPlot& chart, Tracer& t, const Field& v, int steps) {
  const int n = static_cast<int>(v.size());
  t.set("step", steps);
  plane.set_field(n, n, [&](double x, double y) { return v[n - 1 - static_cast<int>(y)][static_cast<int>(x)]; });
  chart.add("average v", steps, total(v) / (n * n));
}

// Run `steps` steps, showing the grid every `show_every` of them, and stop early if v dies out. Returns v.
Field gray_scott(TracedPlane& plane, TracedPlot& chart, Tracer& t, Field u, Field v, double feed, double kill,
                 double du, double dv, int steps, int show_every) {
  show(plane, chart, t, v, 0);
  for (int s = 1; s <= steps; s++) {
    std::tie(u, v) = step(u, v, feed, kill, du, dv);
    if (s % show_every == 0 || s == steps) {
      show(plane, chart, t, v, s);
      if (largest(v) < DEAD) {
        t.note("v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.");
        break;
      }
    }
  }
  return v;
}

void run(const Json& input, Tracer& t) {
  const int n = static_cast<int>(input["size"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Field u(static_cast<std::size_t>(n), std::vector<double>(static_cast<std::size_t>(n), 1.0));
  Field v(static_cast<std::size_t>(n), std::vector<double>(static_cast<std::size_t>(n), 0.0));
  const int drops = static_cast<int>(input["drops"].as_int());
  for (int k = 0; k < drops; k++) {
    const int top = prng.next_int(n);
    const int left = prng.next_int(n);
    for (int r = top; r < top + 3; r++) {
      for (int c = left; c < left + 3; c++) {
        u[r % n][c % n] = 0.5;
        v[r % n][c % n] = 0.5;
      }
    }
  }
  TracedPlane plane = t.plane("v", Json(Json::Object{{"x_min", 0}, {"x_max", n - 1}, {"y_min", 0}, {"y_max", n - 1}}));
  TracedPlot chart = t.plot("reaction", {"average v"}, "step", "v");
  const double feed = input["feed"].as_double();
  const double kill = input["kill"].as_double();
  t.set("F", feed);
  t.set("k", kill);
  gray_scott(plane, chart, t, u, v, feed, kill, input["du"].as_double(), input["dv"].as_double(),
             static_cast<int>(input["steps"].as_int()), static_cast<int>(input["show_every"].as_int()));
}

ALGOVIZ_TOPIC("simulation/gray-scott", run)

}  // namespace
