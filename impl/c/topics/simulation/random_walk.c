// Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//
// After n steps a walker is typically about the square root of n from where it started, not n:
// the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
// it has already visited, and so can walk itself into a dead end.
#include <math.h>

#include "algoviz/topic.h"

static const int DX[4] = {0, 1, 0, -1};  // up, right, down, left
static const int DY[4] = {1, 0, -1, 0};
static const char *const TRAILS[4] = {"tree", "active", "done", "pivot"};  // a colour for each walker's trail

static const char *trail_name(int k) { return av_format("walker %d", k + 1); }

typedef struct {
  int x;
  int y;
} Site;
typedef AV_VEC(Site) Sites;

// Several independent walkers, all starting at the origin and stepping together. Returns where they end.
static Sites random_walks(AvPlane *plane, AvPlot *chart, int walkers, int steps, AvPrng *prng) {
  int *x = AV_NEW(int, walkers);
  int *y = AV_NEW(int, walkers);
  AvInts points = {0};
  const double origin[2] = {0.0, 0.0};
  for (int k = 0; k < walkers; k++) {
    av_push(&points, av_plane_add(plane, 0, 0));
    av_plane_group(plane, points.items[k], k);
    av_plane_path(plane, trail_name(k), origin, 1, false, TRAILS[k % 4]);
  }
  for (int n = 1; n <= steps; n++) {
    int total = 0;  // the sum of the squared distances from the origin
    for (int k = 0; k < walkers; k++) {
      const int d = av_prng_next_int(prng, 4);
      x[k] += DX[d];
      y[k] += DY[d];
      av_plane_move(plane, points.items[k], x[k], y[k]);
      av_plane_extend(plane, trail_name(k), x[k], y[k]);
      total += x[k] * x[k] + y[k] * y[k];
    }
    av_plot_add(chart, "distance", n, sqrt((double)total / walkers));
    av_plot_add(chart, "√n", n, sqrt((double)n));
  }
  Sites ends = {0};
  for (int k = 0; k < walkers; k++) {
    av_push(&ends, (Site){x[k], y[k]});
  }
  return ends;
}

static bool was_visited(const Sites *visited, int x, int y) {
  for (int k = 0; k < visited->len; k++) {
    if (visited->items[k].x == x && visited->items[k].y == y) return true;
  }
  return false;
}

// One walker that only steps onto sites it has not visited. Stops after `steps` or when it is trapped.
// Returns the sites it visited, in order.
static Sites self_avoiding_walk(AvPlane *plane, AvPlot *chart, AvTracer *t, int steps, AvPrng *prng) {
  int x = 0;
  int y = 0;
  Sites visited = {0};
  av_push(&visited, (Site){0, 0});
  Sites sites = {0};
  av_push(&sites, (Site){0, 0});
  const int walker = av_plane_add(plane, 0, 0);
  av_plane_group(plane, walker, 0);
  const double origin[2] = {0.0, 0.0};
  av_plane_path(plane, trail_name(0), origin, 1, false, TRAILS[0]);
  for (int n = 1; n <= steps; n++) {
    int open[4];
    int open_count = 0;
    for (int d = 0; d < 4; d++) {
      if (!was_visited(&visited, x + DX[d], y + DY[d])) {
        open[open_count++] = d;
      }
    }
    if (open_count == 0) {
      av_plane_mark(plane, walker, "rejected");
      av_notef(t, "Trapped after %d steps: every neighbouring site has been visited already.", n - 1);
      break;
    }
    const int d = open[av_prng_next_int(prng, open_count)];
    x += DX[d];
    y += DY[d];
    av_push(&visited, (Site){x, y});
    av_push(&sites, (Site){x, y});
    av_plane_move(plane, walker, x, y);
    av_plane_extend(plane, trail_name(0), x, y);
    av_set(t, "choices", av_int(open_count));
    av_plot_add(chart, "distance", n, sqrt((double)(x * x + y * y)));
    av_plot_add(chart, "√n", n, sqrt((double)n));
  }
  return sites;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "lattice", av_get(input, "plane"));
  const char *series[] = {"distance", "√n"};
  AvPlot *chart = av_plot(t, "distance", series, 2, "steps", "distance from the start");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  if (av_get_bool(input, "self_avoiding")) {
    self_avoiding_walk(plane, chart, t, (int)av_get_int(input, "steps"), &prng);
  } else {
    random_walks(plane, chart, (int)av_get_int(input, "walkers"), (int)av_get_int(input, "steps"), &prng);
  }
}

ALGOVIZ_TOPIC("simulation/random-walk", run);
