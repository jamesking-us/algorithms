// Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//
// Separation: move away from neighbours that are too close. Alignment: match the neighbours'
// average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
// its new velocity from the flock as it was, then all of them move at once. The box wraps around:
// a boid that leaves on one side comes back on the other.
#include <math.h>

#include "algoviz/topic.h"

static const double TAU = 6.283185307179586;

// The shorter way across a box that wraps around: a difference between -size/2 and size/2.
static double wrapped(double d, double size) {
  if (d > size / 2.0) {
    return d - size;
  }
  if (d < -size / 2.0) {
    return d + size;
  }
  return d;
}

// A coordinate that has left the box, brought back in on the other side.
static double inside(double p, double low, double high) {
  if (p >= high) {
    return p - (high - low);
  }
  if (p < low) {
    return p + (high - low);
  }
  return p;
}

typedef struct {
  double separation;
  double alignment;
  double cohesion;
} Weights;

typedef struct {
  double vx;
  double vy;
  AvInts neighbours;
} Steering;

typedef struct {
  double *x, *y, *vx, *vy;
  int *points;
  int count;
  double speed, width, height;
} Flock;

// `count` boids at random places, flying in random directions.
static Flock flock_new(AvPlane *plane, int count, double speed, AvPrng *prng) {
  Flock f = {AV_NEW(double, count),
             AV_NEW(double, count),
             AV_NEW(double, count),
             AV_NEW(double, count),
             AV_NEW(int, count),
             count,
             speed,
             av_plane_x_max(plane) - av_plane_x_min(plane),
             av_plane_y_max(plane) - av_plane_y_min(plane)};
  for (int k = 0; k < count; k++) {
    const double px = av_plane_x_min(plane) + av_prng_next_double(prng) * f.width;
    const double py = av_plane_y_min(plane) + av_prng_next_double(prng) * f.height;
    const double pvx = (2.0 * av_prng_next_double(prng) - 1.0) * speed;
    const double pvy = (2.0 * av_prng_next_double(prng) - 1.0) * speed;
    f.x[k] = px;
    f.y[k] = py;
    f.vx[k] = pvx;
    f.vy[k] = pvy;
    f.points[k] = av_plane_add(plane, px, py);
  }
  return f;
}

// The new velocity of boid i, from the boids within `sight`. Also returns those neighbours.
static Steering steer(const Flock *f, int i, double sight, double personal, const Weights *weights) {
  AvInts neighbours = {0};
  double away_x = 0.0, away_y = 0.0;        // pushes away from boids closer than `personal`
  double toward_x = 0.0, toward_y = 0.0;    // the sum of the offsets to the neighbours
  double heading_x = 0.0, heading_y = 0.0;  // the sum of the neighbours' velocities
  for (int j = 0; j < f->count; j++) {
    if (j == i) {
      continue;
    }
    const double dx = wrapped(f->x[j] - f->x[i], f->width);
    const double dy = wrapped(f->y[j] - f->y[i], f->height);
    const double d2 = dx * dx + dy * dy;  // squared distances: no square root needed to compare them
    if (d2 < sight * sight) {
      av_push(&neighbours, j);
      toward_x += dx;
      toward_y += dy;
      heading_x += f->vx[j];
      heading_y += f->vy[j];
      if (d2 < personal * personal) {
        away_x -= dx;
        away_y -= dy;
      }
    }
  }
  double new_vx = f->vx[i] + weights->separation * away_x;
  double new_vy = f->vy[i] + weights->separation * away_y;
  if (neighbours.len > 0) {
    const double count = (double)neighbours.len;
    new_vx += weights->alignment * (heading_x / count - f->vx[i]) + weights->cohesion * (toward_x / count);
    new_vy += weights->alignment * (heading_y / count - f->vy[i]) + weights->cohesion * (toward_y / count);
  }
  return (Steering){new_vx, new_vy, neighbours};
}

// Keep the direction, at cruising speed: boids turn, but neither stop nor race.
static void cruise(const Flock *f, double new_vx, double new_vy, double *out_vx, double *out_vy) {
  const double speed2 = new_vx * new_vx + new_vy * new_vy;
  if (speed2 == 0.0) {
    *out_vx = new_vx;
    *out_vy = new_vy;
    return;
  }
  const double scale = f->speed / sqrt(speed2);
  *out_vx = new_vx * scale;
  *out_vy = new_vy * scale;
}

// How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1.
static double order(const Flock *f) {
  double sum_x = 0.0, sum_y = 0.0, total = 0.0;
  for (int i = 0; i < f->count; i++) {
    sum_x += f->vx[i];
    sum_y += f->vy[i];
    total += sqrt(f->vx[i] * f->vx[i] + f->vy[i] * f->vy[i]);
  }
  return total > 0.0 ? sqrt(sum_x * sum_x + sum_y * sum_y) / total : 0.0;
}

// A hunter that flies straight across the box. Boids within `fear` of it flee.
typedef struct {
  double x, y, vx, vy, fear, flee;
} Predator;

// Sixteen points round a circle, to show how far a boid can see (32 numbers, x0, y0, ...).
static const double *sight_circle(double x, double y, double radius) {
  double *out = AV_NEW(double, 32);
  for (int k = 0; k < 16; k++) {
    out[2 * k] = x + radius * av_cos(TAU * k / 16);
    out[2 * k + 1] = y + radius * av_sin(TAU * k / 16);
  }
  return out;
}

// Run the flock for `frames` frames. Boid 0 is highlighted, with the neighbours it can see.
static void boids(AvPlane *plane, AvPlot *chart, AvTracer *t, Flock *flock, int frames, double sight,
                  double personal, const Weights *weights, Predator *predator) {
  av_plane_mark(plane, flock->points[0], "active");
  AvInts seen = {0};
  const int hunter = predator ? av_plane_add_labelled(plane, predator->x, predator->y, "predator", "diamond") : -1;
  av_plane_path(plane, "sight", sight_circle(flock->x[0], flock->y[0], sight), 16, true, "active");
  av_plot_add(chart, "order", 0, order(flock));
  double *new_vx = AV_NEW(double, flock->count);
  double *new_vy = AV_NEW(double, flock->count);
  for (int frame = 1; frame <= frames; frame++) {
    av_set(t, "frame", av_int(frame));
    for (int i = 0; i < flock->count; i++) {
      Steering s = steer(flock, i, sight, personal, weights);
      if (predator) {
        const double dx = wrapped(predator->x - flock->x[i], flock->width);
        const double dy = wrapped(predator->y - flock->y[i], flock->height);
        if (dx * dx + dy * dy < predator->fear * predator->fear) {
          s.vx -= predator->flee * dx;  // flee: steer straight away from the predator
          s.vy -= predator->flee * dy;
        }
      }
      cruise(flock, s.vx, s.vy, &new_vx[i], &new_vy[i]);
      if (i == 0 && (seen.len > 0 || s.neighbours.len > 0)) {
        av_plane_mark_all(plane, seen.items, seen.len, "idle");
        seen.len = 0;
        for (int k = 0; k < s.neighbours.len; k++) {
          av_push(&seen, flock->points[s.neighbours.items[k]]);
        }
        av_plane_mark_all(plane, seen.items, seen.len, "frontier");
      }
    }
    // Every boid has decided; now they all move.
    for (int i = 0; i < flock->count; i++) {
      flock->vx[i] = new_vx[i];
      flock->vy[i] = new_vy[i];
      flock->x[i] = inside(flock->x[i] + flock->vx[i], av_plane_x_min(plane), av_plane_x_max(plane));
      flock->y[i] = inside(flock->y[i] + flock->vy[i], av_plane_y_min(plane), av_plane_y_max(plane));
      av_plane_move(plane, flock->points[i], flock->x[i], flock->y[i]);
    }
    av_plane_path(plane, "sight", sight_circle(flock->x[0], flock->y[0], sight), 16, true, "active");
    if (predator) {
      predator->x = inside(predator->x + predator->vx, av_plane_x_min(plane), av_plane_x_max(plane));
      predator->y = inside(predator->y + predator->vy, av_plane_y_min(plane), av_plane_y_max(plane));
      av_plane_move(plane, hunter, predator->x, predator->y);
    }
    av_plot_add(chart, "order", frame, order(flock));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "box", av_get(input, "plane"));
  const char *series[] = {"order"};
  AvPlot *chart = av_plot(t, "alignment", series, 1, "frame", "order, 0 to 1");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Flock flock = flock_new(plane, (int)av_get_int(input, "boids"), av_get_real(input, "speed"), &prng);
  const Weights weights = {av_get_real(input, "separation"), av_get_real(input, "alignment"),
                           av_get_real(input, "cohesion")};
  Predator hunter;
  Predator *predator = NULL;
  if (av_has(input, "predator")) {
    const AvJson *spec = av_get(input, "predator");
    hunter = (Predator){av_at_real(av_get(spec, "at"), 0),       av_at_real(av_get(spec, "at"), 1),
                        av_at_real(av_get(spec, "velocity"), 0), av_at_real(av_get(spec, "velocity"), 1),
                        av_get_real(spec, "fear"),               av_get_real(spec, "flee")};
    predator = &hunter;
  }
  boids(plane, chart, t, &flock, (int)av_get_int(input, "frames"), av_get_real(input, "sight"),
        av_get_real(input, "personal"), &weights, predator);
}

ALGOVIZ_TOPIC("simulation/boids", run);
