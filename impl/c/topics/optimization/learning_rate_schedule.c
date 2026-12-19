// Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//
// Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
// near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
// Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
// warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
#include <string.h>

#include "algoviz/topic.h"

// With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴: a long valley along x whose walls
// (the dy⁴ term) get steeper the further out you are.
typedef struct {
  double cx, cy, a, b, q;
} Surface;

static Surface read_surface(const AvJson *spec) {
  return (Surface){av_at_real(spec, 0), av_at_real(spec, 1), av_at_real(spec, 2), av_at_real(spec, 3),
                   av_at_real(spec, 4)};
}

// The function to minimise. Lower is better.
static double value(const Surface *s, double x, double y) {
  const double dx = x - s->cx;
  const double dy = y - s->cy;
  return s->a * dx * dx + s->b * dy * dy + s->q * dy * dy * dy * dy;
}

static double field(void *context, double x, double y) { return value(context, x, y); }

// The slope at a position: how fast the value rises along x and along y.
static void gradient(const Surface *s, double x, double y, double *gx, double *gy) {
  const double dx = x - s->cx;
  const double dy = y - s->cy;
  *gx = 2.0 * s->a * dx;
  *gy = 2.0 * s->b * dy + 4.0 * s->q * dy * dy * dy;
}

// The trail of each schedule is drawn in the colour its line has on the charts.
static const char *const TRAIL_COLOURS[4] = {"tree", "active", "done", "pivot"};

// The learning rate a schedule gives at a step (steps are numbered from 1).
static double rate_at(const char *schedule, int step, int steps, double peak, int warmup) {
  if (strcmp(schedule, "constant") == 0) return peak;
  if (strcmp(schedule, "step decay") == 0) {
    // Cut to 30% at one third of the run and again at two thirds.
    if (3 * step > 2 * steps) return peak * 0.09;
    if (3 * step > steps) return peak * 0.3;
    return peak;
  }
  if (step <= warmup) return peak * step / warmup;  // climbing in equal steps to the peak
  if (strcmp(schedule, "warm-up") == 0) return peak;
  // "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
  const double progress = (double)(step - warmup) / (steps - warmup);
  return peak * 0.5 * (1.0 + av_cos(AV_PI * progress));
}

// Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
// a peak, and every `every`-th step of a slope. That is enough to draw each schedule's true shape.
static bool is_drawn(const char *schedule, int step, int steps, double peak, int warmup, int every) {
  if (step == 1 || step == steps) return true;
  const double here = rate_at(schedule, step, steps, peak, warmup);
  const double before = rate_at(schedule, step - 1, steps, peak, warmup);
  const double after = rate_at(schedule, step + 1, steps, peak, warmup);
  if (here == before && here == after) return false;
  if (here == before || here == after) return true;
  if (here > before && here > after) return true;
  return step % every == 0;
}

static double clamp(double value, double low, double high) { return value < low ? low : value > high ? high : value; }

// One run of gradient descent with momentum.
typedef struct {
  double x;
  double y;
  double vx;
  double vy;
  double momentum;
} Walker;

static void walker_step(Walker *w, double gx, double gy, double rate, const AvPlane *plane) {
  w->vx = w->momentum * w->vx - rate * gx;
  w->vy = w->momentum * w->vy - rate * gy;
  // A step that would leave the map stops at its edge.
  w->x = clamp(w->x + w->vx, av_plane_x_min(plane), av_plane_x_max(plane));
  w->y = clamp(w->y + w->vy, av_plane_y_min(plane), av_plane_y_max(plane));
}

// A value in thousandths, rounded, so that small values can be read.
static int per_mille(double x) { return (int)(x * 1000.0 + 0.5); }

static const char *joined(const AvStrs *names) {
  const char *text = "";
  for (int k = 0; k < names->len; k++) {
    if (text[0] != '\0') text = av_format("%s, ", text);
    text = av_format("%s%s", text, names->items[k]);
  }
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  const Surface surface = read_surface(av_get(input, "surface"));
  const AvJson *given = av_get(input, "schedules");
  const int count = av_len(given);
  const char **schedules = av_as_strs(given);
  const int steps = (int)av_get_int(input, "steps");
  const double peak = av_get_real(input, "peak");
  const int warmup = (int)av_get_int(input, "warmup");
  const int every = (int)av_get_int(input, "every");
  const double noise_size = av_get_real(input, "noise");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  // The same noise for every schedule: one pair of numbers per step.
  double *noise = AV_NEW(double, 2 * steps);
  for (int n = 0; n < steps; n++) {
    const double nx = av_prng_next_gaussian(&prng);
    const double ny = av_prng_next_gaussian(&prng);
    noise[2 * n] = noise_size * nx;
    noise[2 * n + 1] = noise_size * ny;
  }

  AvPlane *plane = av_plane(t, "valley", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, (void *)&surface, false);
  AvPlot *rates = av_plot(t, "rate", schedules, count, "step", "learning rate");
  av_set(t, "peak rate", av_real(peak));
  // What each schedule will do to the rate, drawn in full before any walk starts.
  for (int k = 0; k < count; k++) {
    const char *name = schedules[k];
    for (int step = 1; step <= steps; step++) {
      if (is_drawn(name, step, steps, peak, warmup, every)) {
        av_plot_add(rates, name, step, rate_at(name, step, steps, peak, warmup));
      }
    }
  }
  AvPlot *chart = av_plot(t, "value", schedules, count, "step", "value");

  const double start_x = av_at_real(av_get(input, "start"), 0);
  const double start_y = av_at_real(av_get(input, "start"), 1);
  Walker *walkers = AV_NEW(Walker, count);
  int *points = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    const Walker walker = {start_x, start_y, 0.0, 0.0, av_get_real(input, "momentum")};
    const int point = av_plane_add_labelled(plane, walker.x, walker.y, schedules[k], "dot");
    av_plane_group(plane, point, k);
    av_plane_path(plane, schedules[k], ((double[]){walker.x, walker.y}), 1, false, TRAIL_COLOURS[k % 4]);
    av_plot_add(chart, schedules[k], 0, value(&surface, walker.x, walker.y));
    walkers[k] = walker;
    points[k] = point;
  }

  const int tail = steps >= 5 ? steps / 5 : 1;  // the last fifth of the run, where a good schedule has settled
  double *tail_total = AV_NEW(double, count);
  double *worst = AV_NEW(double, count);  // the highest value each run reaches after the start
  for (int step = 1; step <= steps; step++) {
    const bool shown = step % every == 0 || step == steps;
    if (shown) av_set(t, "step", av_int(step));
    for (int k = 0; k < count; k++) {
      Walker *walker = &walkers[k];
      const double rate = rate_at(schedules[k], step, steps, peak, warmup);
      double gx, gy;
      gradient(&surface, walker->x, walker->y, &gx, &gy);
      const double noise_x = noise[2 * (step - 1)];
      const double noise_y = noise[2 * (step - 1) + 1];
      walker_step(walker, gx + noise_x, gy + noise_y, rate, plane);
      const double height = value(&surface, walker->x, walker->y);
      if (height > worst[k]) worst[k] = height;
      if (step > steps - tail) tail_total[k] += height;
      if (shown) {
        av_plane_move(plane, points[k], walker->x, walker->y);
        av_plane_extend(plane, schedules[k], walker->x, walker->y);
        av_plot_add(chart, schedules[k], step, height);
      }
    }
  }

  const double start_height = value(&surface, start_x, start_y);
  for (int k = 0; k < count; k++) {
    av_set(t, av_format("%s: highest value x 1000", schedules[k]), av_int(per_mille(worst[k])));
    av_set(t, av_format("%s: mean value at the end x 1000", schedules[k]), av_int(per_mille(tail_total[k] / tail)));
  }
  // A run is "thrown" if it ever climbs to more than twice the value it started at.
  AvStrs threw = {0};
  AvStrs kept = {0};
  bool explained = true;  // whether every thrown run started at the peak rate and every other run started below it
  for (int k = 0; k < count; k++) {
    const bool at_peak = rate_at(schedules[k], 1, steps, peak, warmup) == peak;
    if (worst[k] > 2.0 * start_height) {
      av_push(&threw, schedules[k]);
      explained = explained && at_peak;
    } else {
      av_push(&kept, schedules[k]);
      explained = explained && !at_peak;
    }
  }
  if (threw.len > 0 && kept.len > 0 && explained) {
    av_notef(t, "Starting at the peak rate, the first steps overshoot the steep walls (%s); starting small, they do not (%s)",
             joined(&threw), joined(&kept));
  } else if (threw.len > 0 && kept.len > 0) {
    av_notef(t, "Thrown to more than twice the starting value: %s. Not thrown: %s", joined(&threw), joined(&kept));
  } else if (threw.len > 0) {
    av_note(t, "Every run here is thrown to more than twice its starting value");
  } else {
    av_note(t, "No run is thrown above twice its starting value");
  }
  int best = 0;
  for (int k = 0; k < count; k++) {
    if (tail_total[k] < tail_total[best]) best = k;
  }
  if (count > 1) {
    av_notef(t, "Over the last %d steps, %s stays lowest: %d thousandths on average", tail, schedules[best],
             per_mille(tail_total[best] / tail));
  }
}

ALGOVIZ_TOPIC("optimization/learning-rate-schedule", run);
