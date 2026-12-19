// Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
// k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
// the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
// distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
// stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
// The ranking this gives is compared with exact search.
//
// The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
// the query. The other parts are trained the same way without being drawn.
#include <math.h>

#include "algoviz/topic.h"

static const double LOW = 0.0, HIGH = 10.0;  // the range the data is drawn from

// The squared Euclidean distance between two vectors of the same length.
static double squared(const double *a, const double *b, int n) {
  double total = 0.0;
  for (int k = 0; k < n; k++) {
    const double d = a[k] - b[k];
    total += d * d;
  }
  return total;
}

// Part m of a vector: its coordinates m*width to (m+1)*width - 1.
static double *part_of(const double *v, int m, int width) {
  double *part = AV_NEW(double, width);
  for (int k = 0; k < width; k++) part[k] = v[m * width + k];
  return part;
}

// The centroid closest to the point; the first of them if several are equally close.
static int nearest(const double *point, double *const *centroids, int k, int width) {
  int best = 0;
  double best_distance = squared(point, centroids[0], width);
  for (int c = 1; c < k; c++) {
    const double distance = squared(point, centroids[c], width);
    if (distance < best_distance) {
      best = c;
      best_distance = distance;
    }
  }
  return best;
}

// Vector numbers from the nearest to the farthest; equal distances keep their order.
static int *ranked(const double *distances, int n) {
  AvInts order = {0};
  for (int i = 0; i < n; i++) {
    int k = order.len;
    while (k > 0 && distances[order.items[k - 1]] > distances[i]) k--;
    av_insert(&order, k, i);
  }
  return order.items;
}

// One vector: around a randomly chosen centre, or anywhere in the range.
static double *draw(AvPrng *prng, int dims, bool clustered, double *const *centres, int centre_count, double spread) {
  double *v = AV_NEW(double, dims);
  if (clustered) {
    const double *centre = centres[av_prng_next_int(prng, centre_count)];
    for (int k = 0; k < dims; k++) {
      const double g = av_prng_next_gaussian(prng);
      v[k] = centre[k] + spread * g;
    }
  } else {
    for (int k = 0; k < dims; k++) {
      const double u = av_prng_next_double(prng);
      v[k] = LOW + (HIGH - LOW) * u;
    }
  }
  return v;
}

typedef struct {
  double **centroids;
  int *codes;
} Codebook;

// Lloyd's k-means, started from k distinct points chosen at random. With a plane, the points' groups and
// the centroids are shown as they change.
static Codebook kmeans(double *const *points, int count, int width, int k, int iterations, AvPrng *prng, AvPlane *plane,
                       AvTracer *t) {
  AvInts starts = {0};
  while (starts.len < k) {
    const int i = av_prng_next_int(prng, count);
    if (!av_ints_contains(&starts, i)) av_push(&starts, i);
  }
  double **centroids = AV_NEW(double *, k);
  for (int c = 0; c < k; c++) {
    centroids[c] = AV_NEW(double, width);
    for (int d = 0; d < width; d++) centroids[c][d] = points[starts.items[c]][d];
  }
  int *shown = AV_NEW(int, k);
  if (plane != NULL) {
    for (int c = 0; c < k; c++) {
      const double *centroid = centroids[c];
      shown[c] = av_plane_add_labelled(plane, centroid[0], centroid[1], av_format("c%d", c), "diamond");
    }
  }
  int *codes = AV_NEW(int, count);
  for (int i = 0; i < count; i++) codes[i] = -1;
  double *mean = AV_NEW(double, width);
  for (int iteration = 1; iteration <= iterations; iteration++) {
    int changed = 0;
    for (int i = 0; i < count; i++) {
      const int code = nearest(points[i], centroids, k, width);
      if (code != codes[i]) {
        codes[i] = code;
        changed++;
        if (plane != NULL) av_plane_group(plane, i, code);
      }
    }
    if (plane != NULL) {
      av_set(t, "iteration", av_int(iteration));
      av_set(t, "codes changed", av_int(changed));
    }
    if (changed == 0) break;
    for (int c = 0; c < k; c++) {
      double *centroid = centroids[c];
      int members = 0;
      for (int d = 0; d < width; d++) mean[d] = 0.0;
      for (int i = 0; i < count; i++) {
        if (codes[i] == c) {
          members++;
          for (int d = 0; d < width; d++) mean[d] += points[i][d];
        }
      }
      if (members > 0) {  // an empty cluster keeps its centroid
        for (int d = 0; d < width; d++) centroid[d] = mean[d] / members;
        if (plane != NULL) av_plane_move(plane, shown[c], centroid[0], centroid[1]);
      }
    }
  }
  return (Codebook){centroids, codes};
}

static bool in_top(const int *order, int top, int item) {
  for (int r = 0; r < top; r++) {
    if (order[r] == item) return true;
  }
  return false;
}

// For one more query, untraced: how many of the true `top` nearest vectors the codes also rank in the top.
static int overlap(const double *query, int dims, double *const *vectors, int count, const Codebook *codebooks,
                   int parts, int top) {
  const int width = dims / parts;
  double *approximate = AV_NEW(double, count);
  double *exact = AV_NEW(double, count);
  for (int i = 0; i < count; i++) {
    for (int m = 0; m < parts; m++) {
      const int code = codebooks[m].codes[i];
      approximate[i] += squared(part_of(query, m, width), codebooks[m].centroids[code], width);
    }
    exact[i] = squared(vectors[i], query, dims);
  }
  const int *truth = ranked(exact, count);
  const int *guess = ranked(approximate, count);
  int found = 0;
  for (int r = 0; r < top; r++) {
    if (in_top(truth, top, guess[r])) found++;
  }
  return found;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Among the true nearest");
  av_legend(t, "rejected", "Not among the true nearest");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int count = (int)av_get_int(input, "count");
  const int dims = (int)av_get_int(input, "dims");
  const int parts = (int)av_get_int(input, "parts");
  const int k = (int)av_get_int(input, "centroids");
  const int width = dims / parts;
  const bool clustered = strcmp(av_get_str(input, "data"), "clustered") == 0;
  const double spread = av_get_real(input, "spread");
  const int centre_count = (int)av_get_int(input, "clusters");
  double **centres = AV_NEW(double *, centre_count > 0 ? centre_count : 1);
  for (int c = 0; c < centre_count; c++) {
    double *centre = AV_NEW(double, dims);
    for (int d = 0; d < dims; d++) {
      const double u = av_prng_next_double(&prng);
      centre[d] = LOW + 1.0 + (HIGH - LOW - 2.0) * u;
    }
    centres[c] = centre;
  }
  double **vectors = AV_NEW(double *, count);
  for (int i = 0; i < count; i++) vectors[i] = draw(&prng, dims, clustered, centres, centre_count, spread);
  const double *query = draw(&prng, dims, clustered, centres, centre_count, spread);
  const char **names = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) names[i] = av_format("v%d", i + 1);
  AvPlane *plane = av_plane(t, "part 1", av_get(input, "plane"));
  for (int i = 0; i < count; i++) {
    const double *v = vectors[i];
    av_plane_add_labelled(plane, v[0], v[1], names[i], "dot");
  }
  const int q = av_plane_add_labelled(plane, query[0], query[1], "q", "diamond");
  av_plane_mark(plane, q, "target");
  // Train one codebook per part; only the first is drawn.
  Codebook *codebooks = AV_NEW(Codebook, parts);
  for (int m = 0; m < parts; m++) {
    double **sub = AV_NEW(double *, count);
    for (int i = 0; i < count; i++) sub[i] = part_of(vectors[i], m, width);
    if (m == 1) {
      av_notef(t, "Part 1 has its %d centroids. The other parts are trained the same way, without being drawn", k);
    }
    codebooks[m] = kmeans(sub, count, width, k, (int)av_get_int(input, "iterations"), &prng, m == 0 ? plane : NULL, t);
  }
  const char **columns = AV_NEW(const char *, parts + 2);
  for (int m = 0; m < parts; m++) columns[m] = av_format("part %d", m + 1);
  columns[parts] = "PQ";
  columns[parts + 1] = "exact";
  AvGrid *stored = av_table(t, "codes", names, count, columns, parts + 2);
  for (int i = 0; i < count; i++) {
    for (int m = 0; m < parts; m++) av_grid_set(stored, i, m, codebooks[m].codes[i]);
  }
  av_notef(t, "Each vector of %d numbers is now stored as %d codes of 0 to %d", dims, parts, k - 1);
  const char **centroid_names = AV_NEW(const char *, k);
  for (int c = 0; c < k; c++) centroid_names[c] = av_format("c%d", c);
  AvGrid *lookup = av_table(t, "query to centroids", columns, parts, centroid_names, k);
  for (int m = 0; m < parts; m++) {
    const double *part = part_of(query, m, width);
    for (int c = 0; c < k; c++) av_grid_set_real(lookup, m, c, squared(part, codebooks[m].centroids[c], width));
  }
  double *approximate = AV_NEW(double, count);
  double *exact = AV_NEW(double, count);
  for (int i = 0; i < count; i++) {
    for (int m = 0; m < parts; m++) {
      const double entry = av_grid_get_real(lookup, m, codebooks[m].codes[i]);
      approximate[i] += entry;
    }
    av_grid_set_real(stored, i, parts, approximate[i]);
    exact[i] = squared(vectors[i], query, dims);
    av_grid_set_real(stored, i, parts + 1, exact[i]);
  }
  const int *by_pq = ranked(approximate, count);
  const int *by_exact = ranked(exact, count);
  const int top = (int)av_get_int(input, "top");
  const char **ranks = AV_NEW(const char *, top);
  for (int r = 0; r < top; r++) ranks[r] = av_format("%d", r + 1);
  static const char *const result_columns[] = {"exact", "PQ"};
  AvGrid *results = av_table(t, "nearest", ranks, top, result_columns, 2);
  int found = 0;
  for (int r = 0; r < top; r++) {
    av_grid_set_text(results, r, 0, names[by_exact[r]]);
    av_grid_set_text(results, r, 1, names[by_pq[r]]);
    if (in_top(by_exact, top, by_pq[r])) {
      found++;
      av_grid_mark(results, r, 1, "target");
    } else {
      av_grid_mark(results, r, 1, "rejected");
    }
  }
  av_plane_mark(plane, by_exact[0], "target");
  av_notef(t,
           "Of the %d true nearest vectors, product quantization ranks %d in its top %d, reading %d table entries per "
           "vector instead of %d coordinates",
           top, found, top, parts, dims);
  const int others = (int)av_get_int(input, "more_queries");
  int total = 0;
  for (int j = 0; j < others; j++) {
    const double *extra = draw(&prng, dims, clustered, centres, centre_count, spread);
    total += overlap(extra, dims, vectors, count, codebooks, parts, top);
  }
  av_notef(t, "Over %d more queries drawn the same way, it ranks %s of the true %d in its top %d on average", others,
           decimal((double)total / others), top, top);
}

ALGOVIZ_TOPIC("language-models/product-quantization", run);
