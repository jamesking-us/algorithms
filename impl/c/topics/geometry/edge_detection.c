// Edge detection (Canny) and the Hough transform on a small grey image.
//
// Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
// at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
// neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
// pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
// weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
// written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
#include <math.h>
#include <stdlib.h>

#include "algoviz/topic.h"

// An image of h rows and w columns, row by row.
typedef struct {
  int h, w;
  double *v;
} Image;

typedef struct {
  int k[3][3];
} Kernel;

static const Kernel GAUSS = {{{1, 2, 1}, {2, 4, 2}, {1, 2, 1}}};  // weights out of 16
static const Kernel SOBEL_X = {{{-1, 0, 1}, {-2, 0, 2}, {-1, 0, 1}}};
static const Kernel SOBEL_Y = {{{-1, -2, -1}, {0, 0, 0}, {1, 2, 1}}};
#define TAN_22_5 0.41421356237309503  // tan(22.5 degrees): below this slope the gradient counts as horizontal
#define TAN_67_5 2.414213562373095    // tan(67.5 degrees): above this it counts as vertical
enum { ANGLES = 12 };                 // theta = 0, 15, ..., 165 degrees
enum { STEP = 15 };
enum { SHARP = 3 };  // field samples along each side of a pixel, so that pixels show as blocks

static double COS[ANGLES];
static double SIN[ANGLES];

static void make_tables(void) {
  for (int k = 0; k < ANGLES; k++) {
    const double angle = k * AV_PI / ANGLES;
    COS[k] = av_cos(angle);
    SIN[k] = av_sin(angle);
  }
}

static Image new_image(int h, int w) { return (Image){h, w, AV_NEW(double, h * w)}; }
static double *at(const Image *a, int r, int c) { return &a->v[r * a->w + c]; }

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

// A value that is never negative, rounded to one decimal place for display.
static double tenths(double value) { return (int)(value * 10.0 + 0.5) / 10.0; }

// The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0.
static Image filtered(const Image *image, const Kernel *kernel, double scale) {
  const int h = image->h, w = image->w;
  Image out = new_image(h, w);
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) *at(&out, r, c) = scale > 1.0 ? *at(image, r, c) : 0.0;
  for (int r = 1; r < h - 1; r++) {
    for (int c = 1; c < w - 1; c++) {
      double total = 0.0;
      for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) total += (double)kernel->k[i][j] * *at(image, r - 1 + i, c - 1 + j);
      *at(&out, r, c) = total / scale;
    }
  }
  return out;
}

// The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions.
static void across(double gx, double gy, int *dr, int *dc) {
  const double ax = fabs(gx), ay = fabs(gy);
  if (ay <= TAN_22_5 * ax) {  // the gradient runs left to right: the edge is vertical
    *dr = 0;
    *dc = 1;
  } else if (ay >= TAN_67_5 * ax) {  // the gradient runs up and down: the edge is horizontal
    *dr = 1;
    *dc = 0;
  } else {
    *dr = 1;
    *dc = gx * gy > 0.0 ? 1 : -1;
  }
}

// Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
// across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
static Image thin(const Image *magnitude, const Image *gx, const Image *gy) {
  const int h = magnitude->h, w = magnitude->w;
  Image out = new_image(h, w);
  for (int r = 1; r < h - 1; r++) {
    for (int c = 1; c < w - 1; c++) {
      int dr, dc;
      across(*at(gx, r, c), *at(gy, r, c), &dr, &dc);
      const double m = *at(magnitude, r, c);
      if (m > *at(magnitude, r - dr, c - dc) && m >= *at(magnitude, r + dr, c + dc)) *at(&out, r, c) = m;
    }
  }
  return out;
}

typedef struct {
  int r, c;
} Pixel;

typedef AV_VEC(Pixel) Pixels;

// Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels.
static Pixels hysteresis(AvPlane *picture, const Image *thinned, double low, double high, AvTracer *t) {
  const int h = thinned->h, w = thinned->w;
  int *point = AV_NEW(int, h * w);
  for (int k = 0; k < h * w; k++) point[k] = -1;
  AvInts strong = {0}, weak = {0};
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      if (*at(thinned, r, c) >= low) {
        const int p = av_plane_add(picture, c, h - 1 - r);
        point[r * w + c] = p;
        av_push(*at(thinned, r, c) >= high ? &strong : &weak, p);
      }
    }
  }
  av_plane_mark_all(picture, strong.items, strong.len, "done");
  av_plane_mark_all(picture, weak.items, weak.len, "frontier");
  av_set(t, "strong", av_int(strong.len));
  av_set(t, "weak", av_int(weak.len));
  av_note(t, "Keep each weak pixel that a chain of weak pixels joins to a strong one");
  bool *kept = AV_NEW(bool, h * w);
  Pixels queue = {0};
  int head = 0;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      kept[r * w + c] = *at(thinned, r, c) >= high;
      if (*at(thinned, r, c) >= high) av_push(&queue, (Pixel){r, c});
    }
  }
  while (head < queue.len) {
    const Pixel front = queue.items[head++];
    const int r = front.r, c = front.c;
    for (int dr = -1; dr <= 1; dr++) {
      for (int dc = -1; dc <= 1; dc++) {
        const int nr = r + dr, nc = c + dc;
        if (nr < 0 || nr >= h || nc < 0 || nc >= w) continue;
        if (point[nr * w + nc] >= 0 && !kept[nr * w + nc]) {
          kept[nr * w + nc] = true;
          av_plane_mark(picture, point[nr * w + nc], "done");
          av_push(&queue, (Pixel){nr, nc});
        }
      }
    }
  }
  AvInts lonely = {0};
  Pixels edges = {0};
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      if (point[r * w + c] < 0) continue;
      if (kept[r * w + c])
        av_push(&edges, (Pixel){r, c});
      else
        av_push(&lonely, point[r * w + c]);
    }
  }
  if (lonely.len > 0) {
    av_plane_mark_all(picture, lonely.items, lonely.len, "rejected");
    av_plane_remove_all(picture, lonely.items, lonely.len);
  }
  av_set(t, "edge pixels", av_int(strong.len + weak.len - lonely.len));
  return edges;
}

// The smallest whole number at least as large as the image's diagonal: no rho is larger.
static int reach(int h, int w) {
  int d = 0;
  while (d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1)) d++;
  return d;
}

// The vote counts, indexed [angle][rho + w - 1].
typedef struct {
  int bins;
  int lowest;
  int *v;
} Votes;

static double vote_field(void *context, double a, double p) {
  const Votes *acc = context;
  return (double)acc->v[((int)(a + 0.5) / STEP) * acc->bins + (int)(p - acc->lowest + 0.5)];
}

// Every edge pixel votes once for each angle. Returns the accumulator.
static Votes hough(AvPlane *votes, const Pixels *edges, int h, int w, AvTracer *t) {
  const int lowest = 1 - w;  // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
  const int bins = reach(h, w) - lowest + 1;
  Votes acc = {bins, lowest, AV_NEW(int, ANGLES * bins)};
  for (int n = 0; n < edges->len; n++) {
    const int r = edges->items[n].r, c = edges->items[n].c;
    const double x = c, y = h - 1 - r;
    for (int k = 0; k < ANGLES; k++) {
      const double rho = x * COS[k] + y * SIN[k];
      acc.v[k * bins + ((int)floor(rho + 0.5) - lowest)] += 1;
    }
    if (n + 1 == edges->len || edges->items[n + 1].r != r) {  // show the votes after each row of the image
      av_plane_field_scaled(votes, ANGLES, bins, vote_field, &acc, false, 0, h);
      av_set(t, "votes cast", av_int((n + 1) * ANGLES));
    }
  }
  return acc;
}

// Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already taken
// (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
static Pixels strongest(const Votes *acc, int count, int least) {
  Pixels taken = {0};
  for (int n = 0; n < count; n++) {
    bool picked = false;
    Pixel pick = {0, 0};
    int most = least - 1;
    for (int k = 0; k < ANGLES; k++) {
      const int *row = &acc->v[k * acc->bins];
      for (int b = 0; b < acc->bins; b++) {
        bool near = false;
        for (int q = 0; q < taken.len; q++) {
          const int tk = taken.items[q].r, tb = taken.items[q].c;
          const int dk = (k - tk + ANGLES) % ANGLES;
          if ((dk <= 1 || dk == ANGLES - 1) && abs(b - tb) <= 1) near = true;
        }
        if (row[b] > most && !near) {
          pick = (Pixel){k, b};
          picked = true;
          most = row[b];
        }
      }
    }
    if (!picked) break;
    av_push(&taken, pick);
  }
  return taken;
}

// What the picture's field shows: an image, row 0 along the top, each pixel a square block.
typedef struct {
  const Image *a;
} Shown;

static double shown_field(void *context, double x, double y) {
  const Image *a = ((const Shown *)context)->a;
  const int h = a->h, w = a->w;
  const int ry = (int)(y + 0.5);
  const int cx = (int)(x + 0.5);
  return tenths(*at(a, h - 1 - (h - 1 < ry ? h - 1 : ry), w - 1 < cx ? w - 1 : cx));
}

// Colour the picture with a, to one decimal place.
static void show(AvPlane *picture, const Image *a, double hi) {
  Shown shown = {a};
  av_plane_field_scaled(picture, SHARP * a->w, SHARP * a->h, shown_field, &shown, false, 0, hi);
}

static void run(const AvJson *input, AvTracer *t) {
  make_tables();
  av_legend(t, "done", "Edge");
  av_legend(t, "frontier", "Weak, not yet joined");
  av_legend(t, "rejected", "Weak, alone");
  av_legend(t, "target", "Line found");
  const AvJson *rows = av_get(input, "image");
  const int h = av_len(rows), w = av_len(av_at(rows, 0));
  Image image = new_image(h, w);
  for (int r = 0; r < h; r++) {
    const AvJson *row = av_at(rows, r);
    for (int c = 0; c < av_len(row); c++) *at(&image, r, c) = av_at_real(row, c);
  }
  if (av_has(input, "noise") && av_get_int(input, "noise") > 0) {
    AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
    const int spread = (int)av_get_int(input, "noise");
    for (int r = 0; r < h; r++) {
      for (int c = 0; c < w; c++) {
        const int draw = av_prng_next_int(&prng, 2 * spread + 1);
        const double shaken = *at(&image, r, c) + draw - spread;
        int clamped = (int)shaken;
        if (clamped < 0) clamped = 0;
        if (clamped > 9) clamped = 9;
        *at(&image, r, c) = (double)clamped;
      }
    }
  }
  AvJson *picture_spec = av_json_object();
  av_json_put(picture_spec, "x_min", av_real(-0.5));
  av_json_put(picture_spec, "x_max", av_real(w - 0.5));
  av_json_put(picture_spec, "y_min", av_real(-0.5));
  av_json_put(picture_spec, "y_max", av_real(h - 0.5));
  AvPlane *picture = av_plane(t, "picture", picture_spec);
  AvJson *votes_spec = av_json_object();
  av_json_put(votes_spec, "x_min", av_int(0));
  av_json_put(votes_spec, "x_max", av_int((ANGLES - 1) * STEP));
  av_json_put(votes_spec, "y_min", av_int(1 - w));
  av_json_put(votes_spec, "y_max", av_int(reach(h, w)));
  av_json_put(votes_spec, "x_label", av_str("theta (degrees)"));
  av_json_put(votes_spec, "y_label", av_str("rho"));
  AvPlane *votes = av_plane(t, "votes", votes_spec);

  show(picture, &image, 9);
  av_note(t, "Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less");
  const Image blurred = filtered(&image, &GAUSS, 16.0);
  show(picture, &blurred, 9);
  const Image gx = filtered(&blurred, &SOBEL_X, 1.0);
  const Image gy = filtered(&blurred, &SOBEL_Y, 1.0);
  Image magnitude = new_image(h, w);
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) {
      const double sx = *at(&gx, r, c) * *at(&gx, r, c);
      const double sy = *at(&gy, r, c) * *at(&gy, r, c);
      *at(&magnitude, r, c) = square_root(sx + sy);
    }
  av_note(t, "Sobel: the gradient's strength at each pixel");
  show(picture, &magnitude, 36);
  av_note(t, "Keep only pixels at least as strong as both neighbours across the edge");
  const Image thinned = thin(&magnitude, &gx, &gy);
  show(picture, &thinned, 36);
  const int low = (int)av_get_int(input, "low"), high = (int)av_get_int(input, "high");
  av_set(t, "low", av_int(low));
  av_set(t, "high", av_int(high));
  const Pixels edges = hysteresis(picture, &thinned, low, high, t);
  show(picture, &image, 9);

  av_note(t, "Hough: each edge pixel votes for every line through it, one per angle");
  const Votes acc = hough(votes, &edges, h, w, t);
  const Pixels lines = strongest(&acc, (int)av_get_int(input, "lines"), (int)av_get_int(input, "votes"));
  for (int q = 0; q < lines.len; q++) {
    const int k = lines.items[q].r, b = lines.items[q].c;
    const int rho = b + 1 - w;
    const double cosine = COS[k], sine = SIN[k];
    const int found = av_plane_add_labelled(votes, k * STEP, rho, av_format("%d votes", acc.v[k * acc.bins + b]),
                                            "diamond");
    av_plane_mark(votes, found, "target");
    double ends[4];
    if (fabs(sine) >= fabs(cosine)) {  // closer to horizontal: run across from left to right
      ends[0] = -0.5;
      ends[1] = (rho + 0.5 * cosine) / sine;
      ends[2] = w - 0.5;
      ends[3] = (rho - (w - 0.5) * cosine) / sine;
    } else {
      ends[0] = (rho + 0.5 * sine) / cosine;
      ends[1] = -0.5;
      ends[2] = (rho - (h - 0.5) * sine) / cosine;
      ends[3] = h - 0.5;
    }
    av_plane_path(picture, av_format("theta %d, rho %d", k * STEP, rho), ends, 2, false, "target");
  }
}

ALGOVIZ_TOPIC("geometry/edge-detection", run);
