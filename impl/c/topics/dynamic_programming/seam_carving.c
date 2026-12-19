// Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
// pixels that carries the least energy.
//
// The energy of a pixel is how much the image changes across it: the difference between its left and right
// neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
// row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
// to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
// bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
#include <stdlib.h>

#include "algoviz/topic.h"

// An image: h rows of grey levels, each a growable row so that pixels can be taken out.
typedef struct {
  AvInts *rows;
  int h;
} Image;

enum { GONE = 0 };   // the grey level shown where removed columns used to be
enum { SHARP = 3 };  // field samples along each side of a pixel, so that pixels show as blocks

static Image new_image(int h) { return (Image){AV_NEW(AvInts, h), h}; }

static int width_of(const Image *image) { return image->rows[0].len; }

static int at(const Image *image, int r, int c) { return image->rows[r].items[c]; }

static int imax(int a, int b) { return a > b ? a : b; }

static int imin(int a, int b) { return a < b ? a : b; }

// How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour.
static int energy(const Image *image, int r, int c) {
  const int h = image->h, w = width_of(image);
  const int left = at(image, r, imax(c - 1, 0)), right = at(image, r, imin(c + 1, w - 1));
  const int up = at(image, imax(r - 1, 0), c), down = at(image, imin(r + 1, h - 1), c);
  return abs(right - left) + abs(down - up);
}

// The energy of every pixel of the image.
static Image energies_of(const Image *image) {
  Image energies = new_image(image->h);
  for (int r = 0; r < image->h; r++)
    for (int c = 0; c < width_of(image); c++) av_push(&energies.rows[r], energy(image, r, c));
  return energies;
}

// The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left.
static int above(const AvGrid *cost, int r, int c, int w) {
  int best = c;
  if (c > 0 && av_grid_value(cost, r - 1, c - 1) < av_grid_value(cost, r - 1, best)) best = c - 1;
  if (c + 1 < w && av_grid_value(cost, r - 1, c + 1) < av_grid_value(cost, r - 1, best)) best = c + 1;
  return best;
}

// Fill the cost table for the current width and return the cheapest seam's column in every row.
static int *find_seam(const Image *energies, AvGrid *cost) {
  const int h = energies->h, w = width_of(energies);
  for (int c = 0; c < w; c++) av_grid_set(cost, 0, c, at(energies, 0, c));
  for (int r = 1; r < h; r++)
    for (int c = 0; c < w; c++) av_grid_set(cost, r, c, at(energies, r, c) + av_grid_value(cost, r - 1, above(cost, r, c, w)));
  int end = 0;
  for (int c = 1; c < w; c++)
    if (av_grid_value(cost, h - 1, c) < av_grid_value(cost, h - 1, end)) end = c;
  int *seam = AV_NEW(int, h);
  seam[h - 1] = end;
  for (int r = h - 1; r > 0; r--) seam[r - 1] = above(cost, r, seam[r], w);
  return seam;
}

// What show draws: the image, at the width it started with.
typedef struct {
  const Image *image;
  int width;
} Shown;

static double shown_pixel(void *context, double x, double y) {
  const Shown *s = context;
  const int h = s->image->h, w = width_of(s->image);
  const int r = h - 1 - imin(h - 1, (int)(y + 0.5));
  const int c = imin(s->width - 1, (int)(x + 0.5));
  return (double)(c < w ? at(s->image, r, c) : GONE);
}

// Colour the plane with the image, row 0 along the top, each pixel a square block; columns removed so far
// show as GONE.
static void show(AvPlane *plane, const Image *image, int width, int hi) {
  Shown s = {image, width};
  av_plane_field_scaled(plane, SHARP * width, SHARP * image->h, shown_pixel, &s, false, 0, hi);
}

// Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed.
static Image seam_carving(Image *image, int seams, AvPlane *picture, AvPlane *heat, AvGrid *cost, AvTracer *t) {
  const int h = image->h, width = width_of(image);
  Image original = new_image(h);  // where each remaining pixel started
  for (int r = 0; r < h; r++)
    for (int c = 0; c < width; c++) av_push(&original.rows[r], c);
  Image removed = new_image(h);
  int hottest = 0;
  for (int k = 1; k <= seams; k++) {
    const int w = width_of(image);
    const Image energies = energies_of(image);
    if (k == 1) {
      hottest = at(&energies, 0, 0);
      for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) hottest = imax(hottest, at(&energies, r, c));
    }
    show(heat, &energies, width, hottest);
    const int *seam = find_seam(&energies, cost);
    for (int r = 0; r < h; r++) av_grid_mark(cost, r, seam[r], "path");
    double *line = AV_NEW(double, 2 * h);
    for (int r = 0; r < h; r++) {
      line[2 * r] = seam[r];
      line[2 * r + 1] = h - 1 - r;
    }
    av_plane_path(heat, "seam", line, h, false, "path");
    av_plane_path(picture, "seam", line, h, false, "path");
    const int total = av_grid_value(cost, h - 1, seam[h - 1]);
    av_set(t, "seam energy", av_int(total));
    av_notef(t, "Seam %d costs %d: remove its pixel from every row", k, total);
    for (int r = 0; r < h; r++) {
      const int gone = seam[r];
      av_push(&removed.rows[r], original.rows[r].items[gone]);
      av_remove(&image->rows[r], gone);
      av_remove(&original.rows[r], gone);
      av_grid_mark(cost, r, seam[r], "idle");
      av_grid_clear(cost, r, w - 1);
    }
    av_plane_path(picture, "seam", NULL, 0, false, NULL);
    av_plane_path(heat, "seam", NULL, 0, false, NULL);
    show(picture, image, width, 9);
    const double from = w - 1.5, to = width - 0.5, top = h - 0.5;
    av_plane_filled_path(picture, "removed", ((double[]){from, -0.5, to, -0.5, to, top, from, top}), 4, "rejected");
  }
  return removed;
}

static int ascending(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return (x > y) - (x < y);
}

// The `count` columns whose energies add up to least, ties to the left, in left-to-right order.
static AvInts cheapest_columns(const Image *energies, int count) {
  const int w = width_of(energies);
  int *totals = AV_NEW(int, w);
  for (int c = 0; c < w; c++) {
    int total = 0;
    for (int r = 0; r < energies->h; r++) total += at(energies, r, c);
    totals[c] = total;
  }
  AvInts chosen = {0};
  for (int k = 0; k < count; k++) {
    int pick = -1;
    for (int c = 0; c < w; c++) {
      const bool taken = av_ints_contains(&chosen, c);
      if (!taken && (pick < 0 || totals[c] < totals[pick])) pick = c;
    }
    av_push(&chosen, pick);
  }
  av_sort(chosen.items, chosen.len, sizeof chosen.items[0], ascending);
  return chosen;
}

// The energy, in the original image, of the pixels removed.
static int lost(const Image *energies, const Image *removed) {
  int total = 0;
  for (int r = 0; r < energies->h; r++)
    for (int k = 0; k < removed->rows[r].len; k++) total += at(energies, r, removed->rows[r].items[k]);
  return total;
}

// What the side-by-side picture draws: the three narrowed images with a column between each.
typedef struct {
  const Image *kept;
  int across;
  int narrow;
  int h;
} Side;

static double side_pixel(void *context, double x, double y) {
  const Side *s = context;
  const int c = imin(s->across - 1, (int)(x + 0.5));
  const int row = imin(s->h + 1, (int)(y + 2.5));  // rows 0 and 1 are blank, for the names
  if (row < 2 || c % (s->narrow + 1) == s->narrow) return (double)GONE;
  return (double)at(&s->kept[c / (s->narrow + 1)], s->h + 1 - row, c % (s->narrow + 1));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Seam");
  av_legend(t, "rejected", "Removed");
  const AvJson *rows_json = av_get(input, "image");
  Image start = new_image(av_len(rows_json));
  for (int r = 0; r < start.h; r++) {
    const AvJson *row = av_at(rows_json, r);
    for (int c = 0; c < av_len(row); c++) av_push(&start.rows[r], (int)av_at_int(row, c));
  }
  const int h = start.h, width = width_of(&start);
  const int seams = (int)av_get_int(input, "seams");
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_real(-0.5));
  av_json_put(spec, "x_max", av_real(width - 0.5));
  av_json_put(spec, "y_min", av_real(-0.5));
  av_json_put(spec, "y_max", av_real(h - 0.5));
  AvPlane *picture = av_plane(t, "picture", spec);
  AvPlane *heat = av_plane(t, "energy", spec);
  const char **rows = AV_NEW(const char *, h);
  const char **cols = AV_NEW(const char *, width);
  for (int r = 0; r < h; r++) rows[r] = av_format("%d", r);
  for (int c = 0; c < width; c++) cols[c] = av_format("%d", c);
  AvGrid *cost = av_table(t, "cost", rows, h, cols, width);
  show(picture, &start, width, 9);
  Image image = new_image(h);
  for (int r = 0; r < h; r++) image.rows[r] = av_ints_copy(&start.rows[r]);
  const Image carved = seam_carving(&image, seams, picture, heat, cost, t);

  // Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
  const Image energies = energies_of(&start);
  const AvInts columns = cheapest_columns(&energies, seams);
  Image cropped = new_image(h), dropped = new_image(h);
  for (int r = 0; r < h; r++) {
    for (int c = width - seams; c < width; c++) av_push(&cropped.rows[r], c);
    dropped.rows[r] = av_ints_copy(&columns);
  }
  av_set(t, "energy lost by cropping", av_int(lost(&energies, &cropped)));
  av_set(t, "energy lost by dropping columns", av_int(lost(&energies, &dropped)));
  av_set(t, "energy lost by seams", av_int(lost(&energies, &carved)));
  const int narrow = width - seams;
  Image kept[3];
  const Image *ways[3] = {&cropped, &dropped, &carved};
  for (int k = 0; k < 3; k++) {
    Image picture_kept = new_image(h);
    for (int r = 0; r < h; r++) {
      const AvInts *out = &ways[k]->rows[r];
      for (int c = 0; c < width; c++)
        if (!av_ints_contains(out, c)) av_push(&picture_kept.rows[r], at(&start, r, c));
    }
    kept[k] = picture_kept;
  }
  const int across = 3 * narrow + 2;  // three pictures with a column between each
  AvJson *side_spec = av_json_object();
  av_json_put(side_spec, "x_min", av_real(-0.5));
  av_json_put(side_spec, "x_max", av_real(across - 0.5));
  av_json_put(side_spec, "y_min", av_real(-2.5));
  av_json_put(side_spec, "y_max", av_real(h - 0.5));
  AvPlane *side = av_plane(t, "crop, columns, seams", side_spec);
  Side context = {kept, across, narrow, h};
  av_plane_field_scaled(side, SHARP * across, SHARP * (h + 2), side_pixel, &context, false, 0, 9);
  const char *const names[3] = {"cropped", "columns", "seams"};
  for (int k = 0; k < 3; k++) av_plane_add_labelled(side, k * (narrow + 1) + (narrow - 1) / 2.0, -1.0, names[k], "diamond");
  av_notef(t, "Left to right: cropped, %d cheapest columns dropped, %d seams carved", seams, seams);
}

ALGOVIZ_TOPIC("dynamic-programming/seam-carving", run);
