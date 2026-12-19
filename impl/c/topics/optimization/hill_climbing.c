// Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.
#include "algoviz/topic.h"

typedef struct {
  double cx, cy, tall, wide;
} Hill;

typedef struct {
  const Hill *hills;
  int count;
} Landscape;

// The landscape: a sum of smooth hills. This is what the climber tries to raise.
static double height(const Landscape *land, double x, double y) {
  double total = 0.0;
  for (int k = 0; k < land->count; k++) {
    const Hill *hill = &land->hills[k];
    const double dx = x - hill->cx;
    const double dy = y - hill->cy;
    total += hill->tall * av_exp(-(dx * dx + dy * dy) / (2.0 * hill->wide * hill->wide));
  }
  return total;
}

// The landscape as a field over the plane.
static double field(void *context, double x, double y) { return height(context, x, y); }

// The hills given in the input.
static Landscape read_hills(const AvJson *given) {
  Hill *hills = AV_NEW(Hill, av_len(given));
  for (int k = 0; k < av_len(given); k++) {
    const AvJson *hill = av_at(given, k);
    hills[k] = (Hill){av_at_real(hill, 0), av_at_real(hill, 1), av_at_real(hill, 2), av_at_real(hill, 3)};
  }
  return (Landscape){hills, av_len(given)};
}

typedef struct {
  int dx, dy;
} Direction;

// Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals.
static const Direction DIRECTIONS[8] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {1, -1}, {-1, -1}, {-1, 1}};

// Move the climber uphill until it stands on a local maximum. Return the height it reaches.
static double climb(AvPlane *plane, AvTracer *t, const Landscape *land, int climber, const char *trail, double step,
                    int directions) {
  double here = height(land, av_plane_x(plane, climber), av_plane_y(plane, climber));
  AvInts neighbours = {0};
  while (true) {
    av_set(t, "height", av_real(here));
    // Look one step away in each direction and remember the highest neighbour that beats this position.
    int best = -1;
    double best_height = here;
    neighbours.len = 0;
    for (int d = 0; d < directions; d++) {
      const Direction *direction = &DIRECTIONS[d];
      const double x = av_plane_x(plane, climber) + direction->dx * step;
      const double y = av_plane_y(plane, climber) + direction->dy * step;
      if (x < av_plane_x_min(plane) || x > av_plane_x_max(plane) || y < av_plane_y_min(plane) || y > av_plane_y_max(plane)) {
        continue;  // there is no ground beyond the edge
      }
      const int neighbour = av_plane_add(plane, x, y);
      av_plane_probe(plane, neighbour);
      av_push(&neighbours, neighbour);
      const double there = height(land, x, y);
      if (there > best_height) {
        best = neighbour;
        best_height = there;
      }
    }

    if (best == -1) {
      av_note(t, "No neighbour is higher: this is a local maximum");
      av_plane_remove_all(plane, neighbours.items, neighbours.len);
      return here;
    }
    av_plane_mark(plane, best, "active");
    av_plane_move(plane, climber, av_plane_x(plane, best), av_plane_y(plane, best));
    av_plane_extend(plane, trail, av_plane_x(plane, best), av_plane_y(plane, best));
    av_plane_remove_all(plane, neighbours.items, neighbours.len);
    here = best_height;
  }
}

// Climb from the start, then from `restarts` random places, keeping the highest position reached.
static void hill_climbing(AvPlane *plane, AvTracer *t, const Landscape *land, double start_x, double start_y,
                          double step, int directions, int restarts, AvPrng *prng) {
  double x = start_x;
  double y = start_y;
  int best = -1;
  double best_height = 0.0;
  for (int attempt = 0; attempt <= restarts; attempt++) {
    if (attempt > 0) {
      // A restart: begin again somewhere chosen at random.
      av_set(t, "climb", av_int(attempt + 1));
      x = av_plane_x_min(plane) + av_prng_next_double(prng) * (av_plane_x_max(plane) - av_plane_x_min(plane));
      y = av_plane_y_min(plane) + av_prng_next_double(prng) * (av_plane_y_max(plane) - av_plane_y_min(plane));
    }
    const int climber = av_plane_add_labelled(plane, x, y, "climber", "dot");
    av_plane_probe(plane, climber);
    const char *trail = attempt == 0 ? "trail" : av_format("trail %d", attempt + 1);
    av_plane_path(plane, trail, ((double[]){x, y}), 1, false, NULL);
    const double reached = climb(plane, t, land, climber, trail, step, directions);

    // Keep whichever climber stands higher: the best so far, or this one.
    if (best == -1 || reached > best_height) {
      if (best != -1) av_plane_remove(plane, best);
      best = climber;
      best_height = reached;
      av_plane_mark(plane, best, "done");
    } else {
      av_plane_remove(plane, climber);
    }
    av_set(t, "best height", av_real(best_height));
  }

  av_plane_mark(plane, best, "path");
}

static void run(const AvJson *input, AvTracer *t) {
  Landscape land = read_hills(av_get(input, "hills"));
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, &land, true);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  hill_climbing(plane, t, &land, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1),
                av_get_real(input, "step"), (int)av_get_int(input, "directions"), (int)av_get_int(input, "restarts"),
                &prng);
}

ALGOVIZ_TOPIC("optimization/hill-climbing", run);
