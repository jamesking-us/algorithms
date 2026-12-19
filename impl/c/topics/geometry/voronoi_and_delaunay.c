// Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//
// The tests that decide anything are exact: coordinates are whole numbers and the in-circle
// test is an integer determinant. Circumcentres are fractions, and are turned into floating
// point only to be drawn.
#include <stdbool.h>
#include <stdint.h>

#include "algoviz/topic.h"

// A triangle far larger than the picture that holds every point (0..60): its corners lie
// far outside the plane, so the edges that reach them leave the picture.
static const int64_t SUPER[3][2] = {{-9973, -10007}, {10039, -9967}, {31, 10009}};
enum { STEPS = 48 };  // corners of the polygon drawn for a circle
static const double TURN = 6.283185307179586 / STEPS;

typedef struct {
  int v[3];
} Triangle;
typedef AV_VEC(Triangle) Triangles;

typedef struct {
  int u;
  int v;
} Edge;
typedef AV_VEC(Edge) Edges;

typedef struct {
  double x;
  double y;
} Point;

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
static int64_t in_circle(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t cx, int64_t cy, int64_t dx,
                         int64_t dy) {
  const int64_t adx = ax - dx;
  const int64_t ady = ay - dy;
  const int64_t bdx = bx - dx;
  const int64_t bdy = by - dy;
  const int64_t cdx = cx - dx;
  const int64_t cdy = cy - dy;
  const int64_t ad = adx * adx + ady * ady;
  const int64_t bd = bdx * bdx + bdy * bdy;
  const int64_t cd = cdx * cdx + cdy * cdy;
  return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
}

// The centre of the circle through a, b and c: two exact fractions, one division each.
static Point circumcentre(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t cx, int64_t cy) {
  const int64_t d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
  const int64_t a2 = ax * ax + ay * ay;
  const int64_t b2 = bx * bx + by * by;
  const int64_t c2 = cx * cx + cy * cy;
  const int64_t ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by);
  const int64_t uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax);
  return (Point){(double)ux / (double)d, (double)uy / (double)d};
}

// A circle around (cx, cy) through (px, py), as a polygon of STEPS corners: no square root is needed.
static double *circle(double cx, double cy, double px, double py) {
  const double dx = px - cx;
  const double dy = py - cy;
  double *corners = AV_NEW(double, 2 * STEPS);
  for (int k = 0; k < STEPS; k++) {
    const double c = av_cos(k * TURN);
    const double s = av_sin(k * TURN);
    corners[2 * k] = cx + (dx * c - dy * s);
    corners[2 * k + 1] = cy + (dx * s + dy * c);
  }
  return corners;
}

// Does the triangle have the directed edge u -> v?
static bool has_edge(const Triangle *triangle, int u, int v) {
  for (int k = 0; k < 3; k++) {
    if (triangle->v[k] == u && triangle->v[(k + 1) % 3] == v) return true;
  }
  return false;
}

// Triangles are vertex numbers in counter-clockwise order. Vertices 0 .. n-1 are the points;
// n, n+1 and n+2 are the corners of the super-triangle.
typedef struct {
  AvTracer *t;
  AvPlane *plane;
  int n;
  int64_t *xs;
  int64_t *ys;
  Triangles triangles;
  Edges drawn;  // the edges on screen
  Edges fan;    // the edges made by the last insertion
  int tests;
} Delaunay;

static int64_t X(const Delaunay *d, int v) { return d->xs[v]; }
static int64_t Y(const Delaunay *d, int v) { return d->ys[v]; }
static bool is_super(const Delaunay *d, int v) { return v >= d->n; }
static bool uses_super(const Delaunay *d, const Triangle *tri) {
  return is_super(d, tri->v[0]) || is_super(d, tri->v[1]) || is_super(d, tri->v[2]);
}

static void draw_edge(Delaunay *d, int u, int v, const char *state) {
  const int a = u < v ? u : v;
  const int b = u < v ? v : u;
  if (is_super(d, a)) return;  // both ends are far outside the picture
  bool known = false;
  for (int k = 0; k < d->drawn.len; k++) {
    if (d->drawn.items[k].u == a && d->drawn.items[k].v == b) known = true;
  }
  if (!known) av_push(&d->drawn, (Edge){a, b});
  av_plane_path(d->plane, av_format("edge %d %d", a, b),
                ((double[]){(double)X(d, a), (double)Y(d, a), (double)X(d, b), (double)Y(d, b)}), 2, false, state);
}

static void erase_edge(Delaunay *d, int u, int v) {
  const int a = u < v ? u : v;
  const int b = u < v ? v : u;
  for (int k = 0; k < d->drawn.len; k++) {
    if (d->drawn.items[k].u == a && d->drawn.items[k].v == b) {
      av_remove(&d->drawn, k);
      av_plane_path(d->plane, av_format("edge %d %d", a, b), NULL, 0, false, NULL);
      return;
    }
  }
}

// Is point p strictly inside the circle through the triangle's corners?
static bool circle_contains(const Delaunay *d, const Triangle *tri, int p) {
  return in_circle(X(d, tri->v[0]), Y(d, tri->v[0]), X(d, tri->v[1]), Y(d, tri->v[1]), X(d, tri->v[2]),
                   Y(d, tri->v[2]), X(d, p), Y(d, p)) > 0;
}

// Remove every triangle whose circle holds p, then join p to the edge of the hole.
static void insert(Delaunay *d, int p) {
  for (int k = 0; k < d->fan.len; k++) draw_edge(d, d->fan.items[k].u, d->fan.items[k].v, NULL);
  d->fan.len = 0;
  av_plane_mark(d->plane, p, "active");

  Triangles bad = {0};
  Triangles kept = {0};
  for (int k = 0; k < d->triangles.len; k++) {
    const Triangle triangle = d->triangles.items[k];
    d->tests++;
    if (circle_contains(d, &triangle, p)) {
      av_push(&bad, triangle);
    } else {
      av_push(&kept, triangle);
    }
  }
  av_set(d->t, "in-circle tests", av_int(d->tests));
  av_set(d->t, "cavity triangles", av_int(bad.len));
  int circles = 0;
  for (int k = 0; k < bad.len; k++) {
    const Triangle *tri = &bad.items[k];
    if (!uses_super(d, tri)) {
      const Point centre = circumcentre(X(d, tri->v[0]), Y(d, tri->v[0]), X(d, tri->v[1]), Y(d, tri->v[1]),
                                        X(d, tri->v[2]), Y(d, tri->v[2]));
      av_plane_path(d->plane, av_format("circle %d", circles),
                    circle(centre.x, centre.y, (double)X(d, tri->v[0]), (double)Y(d, tri->v[0])), STEPS, true,
                    "rejected");
      circles++;
    }
  }

  // The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
  // edge is inside the hole, and goes.
  Edges boundary = {0};
  for (int i = 0; i < bad.len; i++) {
    for (int k = 0; k < 3; k++) {
      const int u = bad.items[i].v[k];
      const int v = bad.items[i].v[(k + 1) % 3];
      bool shared = false;
      for (int j = 0; j < bad.len; j++) {
        if (j != i && has_edge(&bad.items[j], v, u)) shared = true;
      }
      if (!shared) {
        av_push(&boundary, (Edge){u, v});
      } else if (u < v) {
        erase_edge(d, u, v);
      }
    }
  }
  d->triangles = kept;
  for (int k = 0; k < boundary.len; k++) {
    const int u = boundary.items[k].u;
    const int v = boundary.items[k].v;
    av_push(&d->triangles, (Triangle){{u, v, p}});
    draw_edge(d, p, u, "active");
    av_push(&d->fan, (Edge){p, u});
  }
  for (int k = 0; k < circles; k++) av_plane_path(d->plane, av_format("circle %d", k), NULL, 0, false, NULL);
  av_plane_mark(d->plane, p, "visited");
  av_set(d->t, "triangles", av_int(d->triangles.len));
}

// Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation.
static void remove_super(Delaunay *d) {
  for (int k = 0; k < d->fan.len; k++) draw_edge(d, d->fan.items[k].u, d->fan.items[k].v, NULL);
  d->fan.len = 0;
  av_note(d->t, "Drop every triangle that uses a corner of the huge triangle");
  Triangles kept = {0};
  for (int i = 0; i < d->triangles.len; i++) {
    const Triangle triangle = d->triangles.items[i];
    if (uses_super(d, &triangle)) {
      for (int k = 0; k < 3; k++) {
        const int u = triangle.v[k];
        const int v = triangle.v[(k + 1) % 3];
        if (is_super(d, u) || is_super(d, v)) erase_edge(d, u, v);  // an edge between two points stays: it is on the hull
      }
    } else {
      av_push(&kept, triangle);
    }
  }
  d->triangles = kept;
  av_set(d->t, "triangles", av_int(d->triangles.len));
  int *points = AV_NEW(int, d->n + 1);
  for (int i = 0; i < d->n; i++) points[i] = i;
  av_plane_mark_all(d->plane, points, d->n, "done");
}

static void triangulate(Delaunay *d) {
  av_push(&d->triangles, (Triangle){{d->n, d->n + 1, d->n + 2}});
  av_note(d->t, "Start with one huge triangle around every point; its corners are far outside the picture");
  for (int p = 0; p < d->n; p++) insert(d, p);
  remove_super(d);
}

// Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that
// share an edge; an edge on the hull gets a ray outwards instead.
static void voronoi(Delaunay *d) {
  av_note(d->t, "The Voronoi diagram: join the circumcentres of every two triangles that share an edge");
  const int count = d->triangles.len;
  Point *centres = AV_NEW(Point, count + 1);
  for (int i = 0; i < count; i++) {
    const Triangle *tri = &d->triangles.items[i];
    const Point centre = circumcentre(X(d, tri->v[0]), Y(d, tri->v[0]), X(d, tri->v[1]), Y(d, tri->v[1]),
                                      X(d, tri->v[2]), Y(d, tri->v[2]));
    centres[i] = centre;
    const double x = centre.x;
    const double y = centre.y;
    if (av_plane_x_min(d->plane) <= x && x <= av_plane_x_max(d->plane) && av_plane_y_min(d->plane) <= y &&
        y <= av_plane_y_max(d->plane)) {
      av_plane_add_labelled(d->plane, x, y, NULL, "diamond");
    }
  }
  int rays = 0;
  for (int i = 0; i < count; i++) {
    const Triangle *triangle = &d->triangles.items[i];
    for (int k = 0; k < 3; k++) {
      const int u = triangle->v[k];
      const int v = triangle->v[(k + 1) % 3];
      int neighbour = -1;
      for (int j = 0; j < count; j++) {
        if (has_edge(&d->triangles.items[j], v, u)) neighbour = j;
      }
      const Point from = centres[i];
      if (neighbour > i) {
        av_plane_path(d->plane, av_format("voronoi %d %d", i, neighbour),
                      ((double[]){from.x, from.y, centres[neighbour].x, centres[neighbour].y}), 2, false, "path");
      } else if (neighbour < 0) {
        // A hull edge: the cell boundary runs out to the right of u -> v, for ever.
        const double out_x = from.x + 100.0 * (double)(Y(d, v) - Y(d, u));
        const double out_y = from.y - 100.0 * (double)(X(d, v) - X(d, u));
        av_plane_path(d->plane, av_format("ray %d", rays), ((double[]){from.x, from.y, out_x, out_y}), 2, false, "path");
        rays++;
      }
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *list = av_get(input, "points");
  const int n = av_len(list);
  int64_t *xs = AV_NEW(int64_t, n + 3);
  int64_t *ys = AV_NEW(int64_t, n + 3);
  for (int i = 0; i < n; i++) {
    xs[i] = av_at_int(av_at(list, i), 0);
    ys[i] = av_at_int(av_at(list, i), 1);
  }
  for (int i = 0; i < n; i++) {
    av_plane_add_labelled(plane, (double)xs[i], (double)ys[i], name(i), "dot");
  }
  for (int k = 0; k < 3; k++) {
    xs[n + k] = SUPER[k][0];
    ys[n + k] = SUPER[k][1];
  }
  Delaunay delaunay = {t, plane, n, xs, ys, {0}, {0}, {0}, 0};
  triangulate(&delaunay);
  voronoi(&delaunay);
}

ALGOVIZ_TOPIC("geometry/voronoi-and-delaunay", run);
