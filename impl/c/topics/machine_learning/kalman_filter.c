// Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//
// The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
// Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
// F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
// with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
// moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
#include "algoviz/topic.h"

static const char *const ROWS[] = {"reading z", "predicted p", "predicted var", "gain K", "estimate p", "estimate v", "variance"};
enum { ROW_COUNT = 7 };

// Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]].
typedef struct {
  double p;
  double v;
  double pp;
  double pv;
  double vv;
} Filter;

// Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]].
static void predict(Filter *f, double q_position, double q_velocity) {
  f->p = f->p + f->v;
  const double next_pp = f->pp + 2.0 * f->pv + f->vv + q_position;
  const double next_pv = f->pv + f->vv;
  const double next_vv = f->vv + q_velocity;
  f->pp = next_pp;
  f->pv = next_pv;
  f->vv = next_vv;
}

// Correct the prediction with a reading of the position whose variance is r. Returns the gain.
static double update(Filter *f, double z, double r) {
  const double s = f->pp + r;  // the variance of the difference between reading and prediction
  const double k_p = f->pp / s;
  const double k_v = f->pv / s;
  const double innovation = z - f->p;
  f->p = f->p + k_p * innovation;
  f->v = f->v + k_v * innovation;
  // P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
  const double next_vv = f->vv - k_v * f->pv;
  const double next_pv = (1.0 - k_p) * f->pv;
  const double next_pp = (1.0 - k_p) * f->pp;
  f->pp = next_pp;
  f->pv = next_pv;
  f->vv = next_vv;
  return k_p;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "No reading");
  const AvJson *readings = av_get(input, "readings");
  const int steps = av_len(readings);
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  AvJson *first = av_json_push(values, av_json(av_json_array()));
  av_json_push(first, av_null());
  for (int k = 0; k < steps; k++) av_json_push(first, av_json(av_at(readings, k)));
  for (int r = 1; r < ROW_COUNT; r++) {
    AvJson *row = av_json_push(values, av_json(av_json_array()));
    for (int k = 0; k <= steps; k++) av_json_push(row, av_null());
  }
  const char **columns = AV_NEW(const char *, steps + 1);
  for (int k = 0; k <= steps; k++) columns[k] = av_format("%d", k);
  av_json_put(spec, "row_labels", av_str_list(ROWS, ROW_COUNT));
  av_json_put(spec, "col_labels", av_str_list(columns, steps + 1));
  AvGrid *table = av_grid(t, "filter", spec);
  AvPlot *track = av_plot(t, "track", ((const char *[]){"truth", "reading", "estimate"}), 3, "time", "position");
  AvPlot *spread = av_plot(t, "uncertainty", ((const char *[]){"variance"}), 1, "time", "position variance");

  Filter kalman = {av_get_real(input, "position"), av_get_real(input, "velocity"), av_get_real(input, "variance"), 0.0,
                   av_get_real(input, "variance")};
  av_grid_set_real(table, 4, 0, kalman.p);
  av_grid_set_real(table, 5, 0, kalman.v);
  av_grid_set_real(table, 6, 0, kalman.pp);
  av_plot_add(track, "estimate", 0, kalman.p);
  av_plot_add(spread, "variance", 0, kalman.pp);
  const AvJson *truth = av_get(input, "truth");
  for (int k = 1; k <= steps; k++) {
    av_plot_add(track, "truth", k, av_at_real(truth, k - 1));
    predict(&kalman, av_get_real(input, "q_position"), av_get_real(input, "q_velocity"));
    av_grid_set_real(table, 1, k, kalman.p);
    av_grid_set_real(table, 2, k, kalman.pp);
    av_plot_add(spread, "variance", k - 0.5, kalman.pp);
    if (av_is_null(av_at(readings, k - 1))) {
      // No reading this step: the prediction is all there is, and its uncertainty stands.
      av_grid_mark(table, 0, k, "rejected");
    } else {
      const double z = av_grid_get_real(table, 0, k);
      av_plot_add(track, "reading", k, z);
      const double gain = update(&kalman, z, av_get_real(input, "r"));
      av_grid_set_real(table, 3, k, gain);
    }
    av_grid_set_real(table, 4, k, kalman.p);
    av_grid_set_real(table, 5, k, kalman.v);
    av_grid_set_real(table, 6, k, kalman.pp);
    av_plot_add(track, "estimate", k, kalman.p);
    av_plot_add(spread, "variance", k, kalman.pp);
  }
}

ALGOVIZ_TOPIC("machine-learning/kalman-filter", run);
