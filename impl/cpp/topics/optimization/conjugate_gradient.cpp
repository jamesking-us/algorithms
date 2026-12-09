// Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
//
// Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
// the residual r = b − A·x points straight downhill and is zero exactly at the solution.
#include <array>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vec = std::array<double, 2>;
using Mat = std::array<Vec, 2>;

// The matrix-vector product A·v.
Vec times(const Mat& a, const Vec& v) { return {a[0][0] * v[0] + a[0][1] * v[1], a[1][0] * v[0] + a[1][1] * v[1]}; }

double dot(const Vec& u, const Vec& v) { return u[0] * v[0] + u[1] * v[1]; }

// f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down.
double energy(const Mat& a, const Vec& b, double x, double y) {
  const Vec v{x, y};
  return 0.5 * dot(v, times(a, v)) - dot(b, v);
}

// r = b − A·x: how far A·x is from b, and the downhill direction.
Vec residual(const Mat& a, const Vec& b, const Vec& x) {
  const Vec ax = times(a, x);
  return {b[0] - ax[0], b[1] - ax[1]};
}

void show(TracedGrid& vectors, int row, const Vec& v) {
  vectors.set_real(row, 0, v[0]);
  vectors.set_real(row, 1, v[1]);
}

// Run both methods from the same start, one step each in turn, until the residual is below the tolerance.
void race(TracedPlane& plane, TracedGrid& vectors, TracedPlot& chart, Tracer& t, const Mat& a, const Vec& b,
          const Vec& start, double tolerance, int max_steps) {
  const double limit = tolerance * tolerance;  // compare squared lengths, so no square root is needed

  // Conjugate gradient: the first direction is the residual itself.
  Vec x = start;
  Vec r = residual(a, b, x);
  Vec p = r;
  double rr = dot(r, r);
  show(vectors, 0, x);
  show(vectors, 1, r);
  show(vectors, 2, p);
  const int cg = plane.add(x[0], x[1], "conjugate gradient");
  plane.path("conjugate gradient trail", {{x[0], x[1]}}, false, "tree");
  chart.add("conjugate gradient", 0, rr);

  // Steepest descent: always along the residual, as far as the bowl keeps going down.
  Vec sd_x = start;
  Vec sd_r = residual(a, b, sd_x);
  double sd_rr = dot(sd_r, sd_r);
  const int sd = plane.add(sd_x[0], sd_x[1], "steepest descent");
  plane.path("steepest descent trail", {{sd_x[0], sd_x[1]}}, false, "active");
  chart.add("steepest descent", 0, sd_rr);

  bool cg_running = rr >= limit;
  bool sd_running = sd_rr >= limit;
  for (int step = 1; step <= max_steps; step++) {
    if (!cg_running && !sd_running) break;
    t.set("step", step);
    if (cg_running) {
      const Vec ap = times(a, p);
      // Go along p to the lowest point of the bowl on that line.
      const double alpha = rr / dot(p, ap);
      t.set("alpha", alpha);
      plane.path("direction", {{x[0], x[1]}, {x[0] + alpha * p[0], x[1] + alpha * p[1]}}, false, "frontier");
      x = {x[0] + alpha * p[0], x[1] + alpha * p[1]};
      r = {r[0] - alpha * ap[0], r[1] - alpha * ap[1]};
      show(vectors, 0, x);
      show(vectors, 1, r);
      plane.move(cg, x[0], x[1]);
      plane.extend("conjugate gradient trail", x[0], x[1]);
      const double rr_next = dot(r, r);
      chart.add("conjugate gradient", step, rr_next);
      if (rr_next < limit) {
        cg_running = false;
        plane.mark(cg, "done");
        plane.path("direction", {});
        t.set("conjugate gradient solved after", step);
      } else {
        // The next direction: the new residual plus a share of the old direction, chosen so that
        // the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
        const double beta = rr_next / rr;
        t.set("beta", beta);
        p = {r[0] + beta * p[0], r[1] + beta * p[1]};
        show(vectors, 2, p);
        rr = rr_next;
      }
    }
    if (sd_running) {
      const Vec ar = times(a, sd_r);
      const double alpha = sd_rr / dot(sd_r, ar);
      sd_x = {sd_x[0] + alpha * sd_r[0], sd_x[1] + alpha * sd_r[1]};
      sd_r = {sd_r[0] - alpha * ar[0], sd_r[1] - alpha * ar[1]};
      sd_rr = dot(sd_r, sd_r);
      plane.move(sd, sd_x[0], sd_x[1]);
      plane.extend("steepest descent trail", sd_x[0], sd_x[1]);
      chart.add("steepest descent", step, sd_rr);
      if (sd_rr < limit) {
        sd_running = false;
        plane.mark(sd, "done");
        t.set("steepest descent solved after", step);
      }
    }
  }

  if (cg_running || sd_running) t.note("Reached the steps limit, " + std::to_string(max_steps));
}

void run(const Json& input, Tracer& t) {
  const Json& m = input["matrix"];
  const Mat a{Vec{m[0][0].as_double(), m[0][1].as_double()}, Vec{m[1][0].as_double(), m[1][1].as_double()}};
  const Vec b{input["rhs"][0].as_double(), input["rhs"][1].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return energy(a, b, x, y); });
  // The exact answer, by Cramer's rule, so the reader can see where both walks are going.
  const double det = a[0][0] * a[1][1] - a[0][1] * a[1][0];
  const int answer = plane.add((b[0] * a[1][1] - a[0][1] * b[1]) / det, (a[0][0] * b[1] - b[0] * a[1][0]) / det,
                               "solution", "diamond");
  plane.mark(answer, "target");
  t.legend("frontier", "Search direction");
  t.legend("tree", "Conjugate gradient");
  t.legend("active", "Steepest descent");
  t.note("Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill");
  TracedGrid vectors = t.table("conjugate gradient", {"x", "residual r", "direction p"}, {"1", "2"});
  TracedPlot chart = t.plot("residual", {"conjugate gradient", "steepest descent"}, "step",
                            "squared length of the residual");
  race(plane, vectors, chart, t, a, b, {input["start"][0].as_double(), input["start"][1].as_double()},
       input["tolerance"].as_double(), static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/conjugate-gradient", run);

}  // namespace
