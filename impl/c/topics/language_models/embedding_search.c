// Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
// vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.
#include <math.h>

#include "algoviz/topic.h"

static const char NAMES[] = "ABCDEFGHIJKLMNOP";
enum { DOT = 0, LENGTH2 = 1, COSINE = 2, RANK = 3 };

// Newton's method with a fixed number of steps, so that every language gets the same digits.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double root = x > 1.0 ? x : 1.0;
  for (int step = 0; step < 40; step++) root = 0.5 * (root + x / root);
  return root;
}

// The cosine of the angle between two vectors, from their dot product and squared lengths.
static double cosine(double dot, double length2, double query_length2) {
  if (length2 * query_length2 <= 0.0) return 0.0;  // a vector of length zero points nowhere: call it unrelated
  return dot / square_root(length2 * query_length2);
}

// Is vector a at a smaller angle to the query than vector b?
//
// The query's length is the same on both sides, so this compares dot·|dot| / length², which is
// the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
static bool more_similar(double dot_a, double length2_a, double dot_b, double length2_b) {
  return dot_a * fabs(dot_a) * length2_b > dot_b * fabs(dot_b) * length2_a;
}

// The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first.
static AvInts top_k(AvPlane *plane, AvGrid *table, int query, const int *points, int count, int k) {
  const double qx = av_plane_x(plane, query);
  const double qy = av_plane_y(plane, query);
  const double query_length2 = qx * qx + qy * qy;
  double *dots = AV_NEW(double, count);
  double *lengths = AV_NEW(double, count);
  AvInts best = {0};
  for (int i = 0; i < count; i++) {
    av_plane_pair(plane, query, points[i]);
    const double x = av_plane_x(plane, points[i]);
    const double y = av_plane_y(plane, points[i]);
    const double dot = qx * x + qy * y;
    const double length2 = x * x + y * y;
    av_grid_set_real(table, i, DOT, dot);
    av_grid_set_real(table, i, LENGTH2, length2);
    av_grid_set_real(table, i, COSINE, cosine(dot, length2, query_length2));
    dots[i] = dot;
    lengths[i] = length2 > 0.0 ? length2 : 1.0;
    // Find where this vector belongs among the best found so far.
    int place = best.len;
    while (place > 0 &&
           more_similar(dot, lengths[i], dots[best.items[place - 1]], lengths[best.items[place - 1]])) {
      place--;
    }
    if (place < k) {
      av_insert(&best, place, i);
      av_plane_mark(plane, points[i], "frontier");
      if (best.len > k) {
        av_plane_mark(plane, points[best.items[k]], "idle");
        best.len--;
      }
    }
  }
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "embeddings", av_get(input, "plane"));
  const AvJson *texts = av_get(input, "texts");
  const int count = av_len(texts);
  const char **rows = AV_NEW(const char *, count);
  for (int i = 0; i < count; i++) rows[i] = av_format("%c: %s", NAMES[i], av_get_str(av_at(texts, i), "text"));
  const char *cols[] = {"dot product", "length squared", "cosine", "rank"};
  AvGrid *table = av_table(t, "similarity", rows, count, cols, 4);
  av_legend(t, "frontier", "Among the k best so far");
  av_legend(t, "path", "In the top k");
  av_legend(t, "target", "Query");
  int *points = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    const double x = av_at_real(av_get(av_at(texts, i), "vector"), 0);
    const double y = av_at_real(av_get(av_at(texts, i), "vector"), 1);
    points[i] = av_plane_add_labelled(plane, x, y, av_format("%c", NAMES[i]), "dot");
    const double xy[4] = {0.0, 0.0, x, y};
    av_plane_path(plane, av_format("vector %c", NAMES[i]), xy, 2, false, NULL);
  }
  const AvJson *query_spec = av_get(input, "query");
  const double qx = av_at_real(av_get(query_spec, "vector"), 0);
  const double qy = av_at_real(av_get(query_spec, "vector"), 1);
  const int query = av_plane_add_labelled(plane, qx, qy, "q", "diamond");
  av_plane_mark(plane, query, "target");
  const double query_xy[4] = {0.0, 0.0, qx, qy};
  av_plane_path(plane, "query vector", query_xy, 2, false, "target");
  av_set(t, "query", av_str(av_get_str(query_spec, "text")));
  const int k = (int)av_get_int(input, "k");
  av_set(t, "k", av_int(k));

  const AvInts best = top_k(plane, table, query, points, count, k);
  const char *names = "";
  for (int rank = 0; rank < best.len; rank++) {
    const int i = best.items[rank];
    av_grid_set(table, i, RANK, rank + 1);
    av_grid_mark(table, i, RANK, "path");
    av_plane_mark(plane, points[i], "path");
    const double xy[4] = {0.0, 0.0, av_plane_x(plane, points[i]), av_plane_y(plane, points[i])};
    av_plane_path(plane, av_format("vector %c", NAMES[i]), xy, 2, false, "path");
    names = av_format("%s%s%c", names, rank > 0 ? ", " : "", NAMES[i]);
  }
  av_set(t, "top k", av_str(names));
}

ALGOVIZ_TOPIC("language-models/embedding-search", run);
