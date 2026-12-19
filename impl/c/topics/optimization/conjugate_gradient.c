// Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
//
// Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
// the residual r = b − A·x points straight downhill and is zero exactly at the solution.
#include "algoviz/topic.h"

typedef struct {
  double v[2];
} Vec;

typedef struct {
  Vec row[2];
} Mat;

// The matrix-vector product A·v.
static Vec times(const Mat *a, Vec v) {
  return (Vec){{a->row[0].v[0] * v.v[0] + a->row[0].v[1] * v.v[1], a->row[1].v[0] * v.v[0] + a->row[1].v[1] * v.v[1]}};
}

static double dot(Vec u, Vec v) { return u.v[0] * v.v[0] + u.v[1] * v.v[1]; }

typedef struct {
  const Mat *a;
  const Vec *b;
} Problem;

// f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down.
static double energy(void *context, double x, double y) {
  const Problem *problem = context;
  const Vec v = {{x, y}};
  return 0.5 * dot(v, times(problem->a, v)) - dot(*problem->b, v);
}

// r = b − A·x: how far A·x is from b, and the downhill direction.
static Vec residual(const Mat *a, Vec b, Vec x) {
  const Vec ax = times(a, x);
  return (Vec){{b.v[0] - ax.v[0], b.v[1] - ax.v[1]}};
}

static void show(AvGrid *vectors, int row, Vec v) {
  av_grid_set_real(vectors, row, 0, v.v[0]);
  av_grid_set_real(vectors, row, 1, v.v[1]);
}

// Run both methods from the same start, one step each in turn, until the residual is below the tolerance.
static void race(AvPlane *plane, AvGrid *vectors, AvPlot *chart, AvTracer *t, const Mat *a, Vec b, Vec start,
                 double tolerance, int max_steps) {
  const double limit = tolerance * tolerance;  // compare squared lengths, so no square root is needed

  // Conjugate gradient: the first direction is the residual itself.
  Vec x = start;
  Vec r = residual(a, b, x);
  Vec p = r;
  double rr = dot(r, r);
  show(vectors, 0, x);
  show(vectors, 1, r);
  show(vectors, 2, p);
  const int cg = av_plane_add_labelled(plane, x.v[0], x.v[1], "conjugate gradient", "dot");
  av_plane_path(plane, "conjugate gradient trail", ((double[]){x.v[0], x.v[1]}), 1, false, "tree");
  av_plot_add(chart, "conjugate gradient", 0, rr);

  // Steepest descent: always along the residual, as far as the bowl keeps going down.
  Vec sd_x = start;
  Vec sd_r = residual(a, b, sd_x);
  double sd_rr = dot(sd_r, sd_r);
  const int sd = av_plane_add_labelled(plane, sd_x.v[0], sd_x.v[1], "steepest descent", "dot");
  av_plane_path(plane, "steepest descent trail", ((double[]){sd_x.v[0], sd_x.v[1]}), 1, false, "active");
  av_plot_add(chart, "steepest descent", 0, sd_rr);

  bool cg_running = rr >= limit;
  bool sd_running = sd_rr >= limit;
  for (int step = 1; step <= max_steps; step++) {
    if (!cg_running && !sd_running) break;
    av_set(t, "step", av_int(step));
    if (cg_running) {
      const Vec ap = times(a, p);
      // Go along p to the lowest point of the bowl on that line.
      const double alpha = rr / dot(p, ap);
      av_set(t, "alpha", av_real(alpha));
      av_plane_path(plane, "direction", ((double[]){x.v[0], x.v[1], x.v[0] + alpha * p.v[0], x.v[1] + alpha * p.v[1]}),
                    2, false, "frontier");
      x = (Vec){{x.v[0] + alpha * p.v[0], x.v[1] + alpha * p.v[1]}};
      r = (Vec){{r.v[0] - alpha * ap.v[0], r.v[1] - alpha * ap.v[1]}};
      show(vectors, 0, x);
      show(vectors, 1, r);
      av_plane_move(plane, cg, x.v[0], x.v[1]);
      av_plane_extend(plane, "conjugate gradient trail", x.v[0], x.v[1]);
      const double rr_next = dot(r, r);
      av_plot_add(chart, "conjugate gradient", step, rr_next);
      if (rr_next < limit) {
        cg_running = false;
        av_plane_mark(plane, cg, "done");
        av_plane_path(plane, "direction", NULL, 0, false, NULL);
        av_set(t, "conjugate gradient solved after", av_int(step));
      } else {
        // The next direction: the new residual plus a share of the old direction, chosen so that
        // the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
        const double beta = rr_next / rr;
        av_set(t, "beta", av_real(beta));
        p = (Vec){{r.v[0] + beta * p.v[0], r.v[1] + beta * p.v[1]}};
        show(vectors, 2, p);
        rr = rr_next;
      }
    }
    if (sd_running) {
      const Vec ar = times(a, sd_r);
      const double alpha = sd_rr / dot(sd_r, ar);
      sd_x = (Vec){{sd_x.v[0] + alpha * sd_r.v[0], sd_x.v[1] + alpha * sd_r.v[1]}};
      sd_r = (Vec){{sd_r.v[0] - alpha * ar.v[0], sd_r.v[1] - alpha * ar.v[1]}};
      sd_rr = dot(sd_r, sd_r);
      av_plane_move(plane, sd, sd_x.v[0], sd_x.v[1]);
      av_plane_extend(plane, "steepest descent trail", sd_x.v[0], sd_x.v[1]);
      av_plot_add(chart, "steepest descent", step, sd_rr);
      if (sd_rr < limit) {
        sd_running = false;
        av_plane_mark(plane, sd, "done");
        av_set(t, "steepest descent solved after", av_int(step));
      }
    }
  }

  if (cg_running || sd_running) av_notef(t, "Reached the steps limit, %d", max_steps);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *m = av_get(input, "matrix");
  const Mat a = {{{{av_at_real(av_at(m, 0), 0), av_at_real(av_at(m, 0), 1)}},
                  {{av_at_real(av_at(m, 1), 0), av_at_real(av_at(m, 1), 1)}}}};
  const Vec b = {{av_at_real(av_get(input, "rhs"), 0), av_at_real(av_get(input, "rhs"), 1)}};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  Problem problem = {&a, &b};
  av_plane_field(plane, 41, 41, energy, &problem, false);
  // The exact answer, by Cramer's rule, so the reader can see where both walks are going.
  const double det = a.row[0].v[0] * a.row[1].v[1] - a.row[0].v[1] * a.row[1].v[0];
  const int answer = av_plane_add_labelled(plane, (b.v[0] * a.row[1].v[1] - a.row[0].v[1] * b.v[1]) / det,
                                           (a.row[0].v[0] * b.v[1] - b.v[0] * a.row[1].v[0]) / det, "solution",
                                           "diamond");
  av_plane_mark(plane, answer, "target");
  av_legend(t, "frontier", "Search direction");
  av_legend(t, "tree", "Conjugate gradient");
  av_legend(t, "active", "Steepest descent");
  av_note(t, "Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill");
  const char *rows[] = {"x", "residual r", "direction p"};
  const char *columns[] = {"1", "2"};
  AvGrid *vectors = av_table(t, "conjugate gradient", rows, 3, columns, 2);
  const char *series[] = {"conjugate gradient", "steepest descent"};
  AvPlot *chart = av_plot(t, "residual", series, 2, "step", "squared length of the residual");
  race(plane, vectors, chart, t, &a, b,
       (Vec){{av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1)}},
       av_get_real(input, "tolerance"), (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/conjugate-gradient", run);
