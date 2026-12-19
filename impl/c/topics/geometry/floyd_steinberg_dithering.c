// Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//
// Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
// shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
// repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
// error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
// rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
// 1/16 below right. What one pixel gets wrong, the next ones make up for.
#include <string.h>

#include "algoviz/topic.h"

// A picture of h rows and w columns, row by row.
typedef struct {
  int h, w;
  double *v;
} Picture;

static const int BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static const int SHARES[4][3] = {{0, 1, 7}, {1, -1, 3}, {1, 0, 5}, {1, 1, 1}};  // (down, right, sixteenths) for each neighbour
enum { DETAILED_ROWS = 2 };  // rows shown pixel by pixel; the rest are shown a row at a time
#define GAP (-0.5)           // the shade of the border between the four pictures
enum { SHARP = 3 };          // field samples along each side of a pixel, so that pixels show as blocks

static Picture new_picture(int h, int w) { return (Picture){h, w, AV_NEW(double, h * w)}; }
static double *at(const Picture *a, int r, int c) { return &a->v[r * a->w + c]; }

static Picture copy_picture(const Picture *a) {
  Picture out = new_picture(a->h, a->w);
  memcpy(out.v, a->v, sizeof(double) * (size_t)(a->h * a->w));
  return out;
}

// White where the grey is at least one half, black elsewhere.
static Picture threshold(const Picture *grey) {
  Picture out = copy_picture(grey);
  for (int k = 0; k < out.h * out.w; k++) out.v[k] = out.v[k] >= 0.5 ? 1.0 : 0.0;
  return out;
}

// White where the grey is above the pixel's own threshold from the tiled Bayer matrix.
static Picture ordered(const Picture *grey) {
  Picture out = copy_picture(grey);
  for (int r = 0; r < grey->h; r++)
    for (int c = 0; c < grey->w; c++) *at(&out, r, c) = *at(grey, r, c) > (BAYER[r % 4][c % 4] + 0.5) / 16.0 ? 1.0 : 0.0;
  return out;
}

// The four pictures in a square, and the plane that shows them.
typedef struct {
  int h, w;
  Picture quadrants[4];
  AvPlane *mosaic;
} Mosaic;

static double shade(void *context, double x, double y) {
  const Mosaic *m = context;
  const int h = m->h, w = m->w;
  int c = (int)(x + 0.5);
  if (c > 2 * w) c = 2 * w;
  int row = (int)(y + 0.5);
  if (row > 2 * h + 1) row = 2 * h + 1;
  if (c == w || row == h || row == 2 * h + 1) return GAP;
  const Picture *picture = &m->quadrants[(row > h ? 0 : 2) + (c > w ? 1 : 0)];
  const double value = *at(picture, row > h ? 2 * h - row : h - 1 - row, c > w ? c - w - 1 : c);
  return value > 0.0 ? (int)(value * 100.0 + 0.5) / 100.0 : value;  // to two places, for display
}

static void update(Mosaic *m) {
  av_plane_field_scaled(m->mosaic, SHARP * (2 * m->w + 1), SHARP * (2 * m->h + 2), shade, m, false, GAP, 1.0);
}

// Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image.
static Picture diffuse(AvGrid *buffer, AvTracer *t, int h, int w, Picture *shown, Mosaic *m) {
  Picture work = new_picture(h, w);
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) *at(&work, r, c) = av_grid_real_value(buffer, r, c);
  Picture out = new_picture(h, w);
  for (int r = 0; r < h; r++) {
    const bool detailed = r < DETAILED_ROWS;
    if (r == DETAILED_ROWS) av_note(t, "The other rows go the same way; each is shown when it is done");
    if (!detailed) av_pause(t);
    for (int c = 0; c < w; c++) {
      const double old = *at(&work, r, c);
      const double now = old >= 0.5 ? 1.0 : 0.0;
      const double error = old - now;
      *at(&out, r, c) = now;
      av_grid_set_real(buffer, r, c, now);
      av_grid_mark(buffer, r, c, now == 1.0 ? "visited" : "done");
      for (int s = 0; s < 4; s++) {
        const int *share = SHARES[s];
        const int nr = r + share[0], nc = c + share[1];
        if (nr < h && 0 <= nc && nc < w) {
          *at(&work, nr, nc) += error * share[2] / 16.0;
          av_grid_set_real(buffer, nr, nc, *at(&work, nr, nc));
        }
      }
    }
    if (!detailed) {
      av_resume(t);
      for (int c = 0; c < w; c++) {
        av_grid_set_real(buffer, r, c, *at(&out, r, c));
        av_grid_mark(buffer, r, c, *at(&out, r, c) == 1.0 ? "visited" : "done");
      }
    }
    for (int c = 0; c < w; c++) *at(shown, r, c) = *at(&out, r, c);
    update(m);
  }
  return out;
}

// The share of white pixels, in percent, rounded down.
static int white_share(const Picture *picture) {
  int white = 0;
  for (int k = 0; k < picture->h * picture->w; k++)
    if (picture->v[k] == 1.0) white++;
  return white * 100 / (picture->h * picture->w);
}

// The average grey, in percent of white, rounded down.
static int white_share_of_grey(const Picture *grey) {
  double total = 0.0;
  for (int k = 0; k < grey->h * grey->w; k++) total += grey->v[k];
  return (int)(total * 100.0 / (double)(grey->h * grey->w));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "White");
  av_legend(t, "done", "Black");
  const int levels = (int)av_get_int(input, "levels");
  const AvJson *image = av_get(input, "image");
  const int h = av_len(image), w = av_len(av_at(image, 0));
  Picture grey = new_picture(h, w);
  for (int r = 0; r < h; r++) {
    const AvJson *row = av_at(image, r);
    for (int c = 0; c < av_len(row); c++) *at(&grey, r, c) = (double)av_at_int(row, c) / levels;
  }
  // Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
  // between them and a row above each pair for its name.
  Picture blank = new_picture(h, w);
  for (int k = 0; k < h * w; k++) blank.v[k] = GAP;
  Mosaic m = {h, w, {copy_picture(&grey), copy_picture(&blank), copy_picture(&blank), copy_picture(&blank)}, NULL};
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_real(-0.5));
  av_json_put(spec, "x_max", av_real(2 * w + 0.5));
  av_json_put(spec, "y_min", av_real(-0.5));
  av_json_put(spec, "y_max", av_real(2 * h + 1.5));
  m.mosaic = av_plane(t, "pictures", spec);

  const char *const names[4] = {"grey", "threshold", "Bayer 4x4", "error diffusion"};
  for (int k = 0; k < 4; k++) {
    const double y = k < 2 ? 2 * h + 1 : h;
    av_plane_add_labelled(m.mosaic, (w + 1) * (k % 2) + (w - 1) / 2.0, y, names[k], "diamond");
  }
  update(&m);
  av_set(t, "grey", av_int(white_share_of_grey(&grey)));

  m.quadrants[1] = threshold(&grey);
  update(&m);
  av_set(t, "threshold", av_int(white_share(&m.quadrants[1])));
  av_note(t, "Threshold at one half: every shade becomes black or white, and the steps between them are lost");

  m.quadrants[2] = ordered(&grey);
  update(&m);
  av_set(t, "Bayer", av_int(white_share(&m.quadrants[2])));
  av_note(t, "Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix");

  av_note(t, "Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below");
  const char **rows = AV_NEW(const char *, h);
  const char **cols = AV_NEW(const char *, w);
  for (int r = 0; r < h; r++) rows[r] = av_format("%d", r);
  for (int c = 0; c < w; c++) cols[c] = av_format("%d", c);
  AvJson *grid_spec = av_json_object();
  AvJson *values = av_json_put(grid_spec, "values", av_json(av_json_array()));
  for (int r = 0; r < h; r++) av_json_push(values, av_real_list(at(&grey, r, 0), w));
  av_json_put(grid_spec, "row_labels", av_str_list(rows, h));
  av_json_put(grid_spec, "col_labels", av_str_list(cols, w));
  AvGrid *buffer = av_grid(t, "buffer", grid_spec);
  const Picture out = diffuse(buffer, t, h, w, &m.quadrants[3], &m);
  av_set(t, "diffusion", av_int(white_share(&out)));
}

ALGOVIZ_TOPIC("geometry/floyd-steinberg-dithering", run);
