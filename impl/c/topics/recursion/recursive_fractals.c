// Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//
// The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
// 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
// size. The H-tree draws an H and then a half-size H on each of its four tips.
#include "algoviz/topic.h"

typedef struct {
  double x;
  double y;
} Point;

#define THIRD_TURN (AV_PI / 3)  // 60 degrees

// Draws one fractal on a plane; av_enter shows the depth of each call.
typedef struct {
  AvPlane *plane;
  AvTracer *t;
  int pieces;  // the smallest pieces drawn so far
} Fractals;

// Draw a Koch curve from (x, y) heading at `angle`; return where it ends.
static Point koch(Fractals *f, double x, double y, double angle, double length, int depth) {
  av_enter_with(f->t, "koch", {"depth", av_int(depth)});
  if (depth == 0) {
    // A plain segment: walk `length` in the direction of `angle`.
    const double end_x = x + length * av_cos(angle);
    const double end_y = y + length * av_sin(angle);
    av_plane_extend(f->plane, "curve", end_x, end_y);
    f->pieces++;
    av_set(f->t, "segments", av_int(f->pieces));
    av_exit(f->t);
    return (Point){end_x, end_y};
  }
  const double part = length / 3;
  // Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
  Point at = koch(f, x, y, angle, part, depth - 1);
  at = koch(f, at.x, at.y, angle + THIRD_TURN, part, depth - 1);
  at = koch(f, at.x, at.y, angle - THIRD_TURN, part, depth - 1);
  at = koch(f, at.x, at.y, angle, part, depth - 1);
  av_exit(f->t);
  return at;
}

static void triangle_path(AvPlane *plane, const char *name, const Point *corners, const char *state) {
  const double xy[] = {corners[0].x, corners[0].y, corners[1].x, corners[1].y, corners[2].x, corners[2].y};
  av_plane_path(plane, name, xy, 3, true, state);
}

// Draw the Sierpinski triangle inside the triangle with these three corners.
static void sierpinski(Fractals *f, const Point *corners, int depth) {
  av_enter_with(f->t, "sierpinski", {"depth", av_int(depth)});
  if (depth == 0) {
    f->pieces++;
    triangle_path(f->plane, av_format("triangle %d", f->pieces), corners, "path");
    av_set(f->t, "triangles", av_int(f->pieces));
    av_exit(f->t);
    return;
  }
  triangle_path(f->plane, "splitting", corners, "active");
  const Point a = corners[0], b = corners[1], c = corners[2];
  const Point ab = {(a.x + b.x) / 2, (a.y + b.y) / 2};
  const Point bc = {(b.x + c.x) / 2, (b.y + c.y) / 2};
  const Point ca = {(c.x + a.x) / 2, (c.y + a.y) / 2};
  // Keep the three corner triangles; the middle one, upside down, is left empty.
  sierpinski(f, (Point[]){a, ab, ca}, depth - 1);
  sierpinski(f, (Point[]){ab, b, bc}, depth - 1);
  sierpinski(f, (Point[]){ca, bc, c}, depth - 1);
  av_exit(f->t);
}

// Draw an H centred on (x, y), `size` wide and tall, then a smaller H-tree on each of its four tips.
static void h_tree(Fractals *f, double x, double y, double size, int depth) {
  av_enter_with(f->t, "h_tree", {"depth", av_int(depth)});
  const double half = size / 2;
  const double west = x - half;
  const double east = x + half;
  const double north = y + half;
  const double south = y - half;
  f->pieces++;
  // One stroke: down the left bar, across the middle, up the right bar.
  const double xy[] = {west, north, west, south, west, y, east, y, east, north, east, south};
  av_plane_path(f->plane, av_format("H %d", f->pieces), xy, 6, false, depth == 0 ? "path" : "tree");
  av_set(f->t, "H shapes", av_int(f->pieces));
  if (depth > 0) {
    const Point tips[] = {{west, north}, {west, south}, {east, north}, {east, south}};
    for (int k = 0; k < 4; k++) {
      h_tree(f, tips[k].x, tips[k].y, half, depth - 1);
    }
  }
  av_exit(f->t);
}

// Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has.
static int draw_fractal(AvPlane *plane, AvTracer *t, const char *shape, int depth) {
  Fractals fractals = {plane, t, 0};
  const double width = av_plane_x_max(plane) - av_plane_x_min(plane);
  const double middle_x = av_plane_x_min(plane) + width / 2;
  const double middle_y = av_plane_y_min(plane) + (av_plane_y_max(plane) - av_plane_y_min(plane)) / 2;
  const double rise = av_sin(THIRD_TURN);  // the height of an equilateral triangle with sides of 1
  if (strcmp(shape, "koch") == 0) {
    const double size = width * 8 / 10;
    const double x = middle_x - size / 2;
    const double y = middle_y - size * rise / 6;  // the bump in the middle stands size * rise / 3 high
    av_plane_extend(plane, "curve", x, y);
    koch(&fractals, x, y, 0.0, size, depth);
  } else if (strcmp(shape, "snowflake") == 0) {
    // Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
    const double size = width * 7 / 10;
    const double x = middle_x - size / 2;
    const double y = middle_y + size * rise / 3;
    av_plane_extend(plane, "curve", x, y);
    Point at = koch(&fractals, x, y, 0.0, size, depth);
    at = koch(&fractals, at.x, at.y, -2 * THIRD_TURN, size, depth);
    koch(&fractals, at.x, at.y, 2 * THIRD_TURN, size, depth);
  } else if (strcmp(shape, "sierpinski") == 0) {
    const double size = width * 8 / 10;
    const double left = middle_x - size / 2;
    const double bottom = middle_y - size * rise / 2;
    const Point corners[] = {{left, bottom}, {left + size, bottom}, {middle_x, bottom + size * rise}};
    sierpinski(&fractals, corners, depth);
    av_plane_path(plane, "splitting", NULL, 0, false, NULL);
  } else {
    h_tree(&fractals, middle_x, middle_y, width * 45 / 100, depth);
  }
  return fractals.pieces;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  draw_fractal(plane, t, av_get_str(input, "shape"), (int)av_get_int(input, "depth"));
}

ALGOVIZ_TOPIC("recursion/recursive-fractals", run);
