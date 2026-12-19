// Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
// (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
// gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
// horizon.
#include "algoviz/topic.h"

static const double LN2 = 0.6931471805599453;
enum { EPOCHS = 300 };
static const double RATE = 0.5;
static const char *const STATE[] = {"target", "frontier"};  // how the first and the second system's curves are drawn

typedef struct {
  double centre;
  double bias;
  double slope;
} Fit;

// The length on a log scale: log2 of the minutes, so one unit is a doubling.
static double doublings(double minutes) { return av_log(minutes) / LN2; }

// The average of -log(probability the curve gave to what happened).
static double log_loss(const double *xs, const int *passed, int n, double centre, double bias, double slope) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    const double z = bias + slope * (xs[i] - centre);
    const double margin = passed[i] == 1 ? z : -z;
    total += av_log(1.0 + av_exp(-margin));
  }
  return total / (double)n;
}

enum { CURVE_POINTS = 33 };

// The fitted probability of success, sampled across the plane, as x0, y0, x1, y1, ...
static void curve(const AvPlane *plane, double centre, double bias, double slope, double *xy) {
  for (int k = 0; k < CURVE_POINTS; k++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / 32;
    xy[2 * k] = x;
    xy[2 * k + 1] = av_sigmoid(bias + slope * (x - centre));
  }
}

// Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the log
// length and centre is the mean of the xs. Return centre, bias and slope.
static Fit fit(const char *name, const char *state, const double *xs, const int *passed, int n, AvPlane *plane,
               AvPlot *chart) {
  double centre = 0.0;
  for (int i = 0; i < n; i++) centre += xs[i];
  centre /= n;
  double bias = 0.0;
  double slope = 0.0;
  av_plot_add(chart, name, 0, log_loss(xs, passed, n, centre, bias, slope));
  double xy[2 * CURVE_POINTS];
  for (int epoch = 1; epoch <= EPOCHS; epoch++) {
    double grad_bias = 0.0;
    double grad_slope = 0.0;
    for (int i = 0; i < n; i++) {
      const double error = av_sigmoid(bias + slope * (xs[i] - centre)) - passed[i];
      grad_bias += error;
      grad_slope += error * (xs[i] - centre);
    }
    bias -= RATE * grad_bias / n;
    slope -= RATE * grad_slope / n;
    if (epoch <= 10 || epoch % 10 == 0) {  // every early step, then every tenth
      curve(plane, centre, bias, slope, xy);
      av_plane_path(plane, name, xy, CURVE_POINTS, false, state);
      av_plot_add(chart, name, epoch, log_loss(xs, passed, n, centre, bias, slope));
    }
  }
  return (Fit){centre, bias, slope};
}

// The log length at which the fitted curve crosses one half, or nothing (false) if success does not fall
// with length.
static bool horizon(double centre, double bias, double slope, double *crossing) {
  if (slope >= 0.0) return false;
  *crossing = centre - bias / slope;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "tasks", av_get(input, "plane"));
  const double half[] = {av_plane_x_min(plane), 0.5, av_plane_x_max(plane), 0.5};
  av_plane_path(plane, "50%", half, 2, false, NULL);
  const AvJson *systems = av_get(input, "systems");
  const int count = av_len(systems);
  const char **names = AV_NEW(const char *, count);
  for (int s = 0; s < count; s++) names[s] = av_get_str(av_at(systems, s), "name");
  AvPlot *chart = av_plot(t, "log loss", names, count, "epoch", "log loss");
  for (int s = 0; s < count; s++) {
    const char *name = names[s];
    av_legend(t, STATE[s], name);
    const AvJson *tasks = av_get(av_at(systems, s), "tasks");
    const int n = av_len(tasks);
    double *xs = AV_NEW(double, n);
    int *passed = AV_NEW(int, n);
    for (int i = 0; i < n; i++) {
      const AvJson *task = av_at(tasks, i);
      const double x = doublings((double)av_at_int(task, 0));
      const int outcome = (int)av_at_int(task, 1);
      // Passes sit along the top and fails along the bottom; the second system a little inside.
      const int point = av_plane_add(plane, x, outcome == 1 ? 1.0 - 0.06 * s : 0.06 * s);
      av_plane_mark(plane, point, STATE[s]);
      xs[i] = x;
      passed[i] = outcome;
    }
    const Fit model = fit(name, STATE[s], xs, passed, n, plane, chart);
    double crossing = 0.0;
    const bool crosses = horizon(model.centre, model.bias, model.slope, &crossing);
    double shortest = xs[0];
    double longest = xs[0];
    for (int i = 0; i < n; i++) {
      if (xs[i] < shortest) shortest = xs[i];
      if (xs[i] > longest) longest = xs[i];
    }
    if (!crosses || crossing > longest + 6.0 || crossing < shortest - 6.0) {
      av_notef(t, "%s: the fitted curve does not cross 50%% anywhere near these task lengths, so they give no horizon",
               name);
      continue;
    }
    const int minutes = (int)(av_exp(crossing * LN2) + 0.5);
    if (av_plane_x_min(plane) <= crossing && crossing <= av_plane_x_max(plane)) {
      const int marker = av_plane_add_labelled(plane, crossing, 0.5, av_format("%s: %d min", name, minutes), "diamond");
      av_plane_mark(plane, marker, STATE[s]);
    }
    av_set(t, av_format("horizon of %s (minutes)", name), av_int(minutes));
    const char *found = av_format("%s: the curve crosses 50%% at about %d minutes, ", name, minutes);
    if (crossing > longest) {
      av_notef(t,
               "%sbeyond the longest task tried. That is an extrapolation: the suite needs longer tasks to pin it down",
               found);
    } else if (crossing < shortest) {
      av_notef(t,
               "%sbelow the shortest task tried. That is an extrapolation: the suite needs shorter tasks to pin it down",
               found);
    } else {
      av_notef(t, "%sits 50%% time horizon", found);
    }
  }
}

ALGOVIZ_TOPIC("agents/time-horizon", run);
