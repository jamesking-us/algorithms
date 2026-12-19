// Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//
// Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
// To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
// triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
#include "algoviz/topic.h"

// The colour of each triangle in turn.
static const char *const STATES[5] = {"frontier", "active", "tree", "pivot", "target"};

typedef struct {
  double x, y, z;
} Vertex;

typedef struct {
  Vertex corners[3];
} Triangle;

// Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b.
static double edge(double ax, double ay, double bx, double by, double px, double py) {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static double min3(double a, double b, double c) {
  double m = a;
  if (b < m) m = b;
  if (c < m) m = c;
  return m;
}

static double max3(double a, double b, double c) {
  double m = a;
  if (b > m) m = b;
  if (c > m) m = c;
  return m;
}

// Rasterize one triangle into the buffers. Counts how many pixels it painted and how many were hidden.
static void draw_triangle(AvGrid *depth, AvGrid *colour, AvTracer *t, const char *name, const char *state,
                          Triangle triangle) {
  double x0 = triangle.corners[0].x, y0 = triangle.corners[0].y, z0 = triangle.corners[0].z;
  double x1 = triangle.corners[1].x, y1 = triangle.corners[1].y, z1 = triangle.corners[1].z;
  double x2 = triangle.corners[2].x, y2 = triangle.corners[2].y, z2 = triangle.corners[2].z;
  double area = edge(x0, y0, x1, y1, x2, y2);
  if (area < 0) {  // listed clockwise: swap two corners so that "inside" means left of every edge
    double swap = x1;
    x1 = x2;
    x2 = swap;
    swap = y1;
    y1 = y2;
    y2 = swap;
    swap = z1;
    z1 = z2;
    z2 = swap;
    area = -area;
  }
  if (area == 0) return;  // seen edge-on: it covers no area
  const int rows = av_grid_rows(depth);
  const int cols = av_grid_cols(depth);
  int left = (int)min3(x0, x1, x2);
  if (left < 0) left = 0;
  int right = (int)max3(x0, x1, x2);
  if (right > cols - 1) right = cols - 1;
  int bottom = (int)min3(y0, y1, y2);
  if (bottom < 0) bottom = 0;
  int top = (int)max3(y0, y1, y2);
  if (top > rows - 1) top = rows - 1;

  int painted = 0;
  int hidden = 0;
  for (int py = top; py >= bottom; py--) {
    for (int px = left; px <= right; px++) {
      const double cx = px + 0.5;  // the pixel's centre
      const double cy = py + 0.5;
      const double w0 = edge(x1, y1, x2, y2, cx, cy);
      const double w1 = edge(x2, y2, x0, y0, cx, cy);
      const double w2 = edge(x0, y0, x1, y1, cx, cy);
      if (w0 < 0 || w1 < 0 || w2 < 0) continue;  // the centre is outside the triangle
      // The weights say how near the centre is to each corner; they blend the corners' depths.
      const double z = (w0 * z0 + w1 * z1 + w2 * z2) / area;
      const int r = rows - 1 - py;
      const double stored = av_grid_get_real(depth, r, px);
      if (z < stored) {
        av_grid_set_real(depth, r, px, z);
        av_grid_set_text(colour, r, px, name);
        av_grid_mark(colour, r, px, state);
        painted++;
      } else {
        hidden++;
      }
    }
  }
  av_set(t, "painted", av_int(painted));
  av_set(t, "hidden", av_int(hidden));
}

static void run(const AvJson *input, AvTracer *t) {
  const int width = (int)av_get_int(input, "width");
  const int height = (int)av_get_int(input, "height");
  const double far = av_get_real(input, "far");
  const char **rows = AV_NEW(const char *, height);
  for (int y = height - 1; y >= 0; y--) rows[height - 1 - y] = av_format("%d", y);
  const char **cols = AV_NEW(const char *, width);
  for (int x = 0; x < width; x++) cols[x] = av_format("%d", x);
  AvJson *scene_spec = av_json_object();
  av_json_put(scene_spec, "x_min", av_int(0));
  av_json_put(scene_spec, "x_max", av_int(width));
  av_json_put(scene_spec, "y_min", av_int(0));
  av_json_put(scene_spec, "y_max", av_int(height));
  AvPlane *scene = av_plane(t, "scene", scene_spec);
  const AvJson *shapes = av_get(input, "triangles");
  const int count = av_len(shapes);
  Triangle *triangles = AV_NEW(Triangle, count);
  for (int k = 0; k < count; k++) {
    const AvJson *shape = av_at(shapes, k);
    for (int c = 0; c < 3; c++) {
      const AvJson *corner = av_at(shape, c);
      triangles[k].corners[c] = (Vertex){av_at_real(corner, 0), av_at_real(corner, 1), av_at_real(corner, 2)};
    }
  }
  for (int k = 0; k < count; k++) {
    const char *name = av_format("%c", (char)('A' + k));
    const char *state = STATES[k % 5];
    const Vertex *corners = triangles[k].corners;
    av_legend(t, state, av_format("Triangle %s", name));
    av_plane_path(scene, name,
                  ((double[]){corners[0].x, corners[0].y, corners[1].x, corners[1].y, corners[2].x, corners[2].y}), 3,
                  true, state);
    const int centre = av_plane_add_labelled(scene, (corners[0].x + corners[1].x + corners[2].x) / 3.0,
                                             (corners[0].y + corners[1].y + corners[2].y) / 3.0, name, "diamond");
    av_plane_mark(scene, centre, state);
  }
  // Every pixel starts as far away as anything can be, with no colour.
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  double *row = AV_NEW(double, width);
  for (int x = 0; x < width; x++) row[x] = far;
  for (int r = 0; r < height; r++) av_json_push(values, av_real_list(row, width));
  av_json_put(spec, "row_labels", av_str_list(rows, height));
  av_json_put(spec, "col_labels", av_str_list(cols, width));
  AvGrid *depth = av_grid(t, "depth", spec);
  AvGrid *colour = av_table(t, "colour", rows, height, cols, width);
  for (int k = 0; k < count; k++) {
    const char *name = av_format("%c", (char)('A' + k));
    av_notef(t, "Draw triangle %s", name);
    draw_triangle(depth, colour, t, name, STATES[k % 5], triangles[k]);
  }
}

ALGOVIZ_TOPIC("geometry/z-buffer", run);
