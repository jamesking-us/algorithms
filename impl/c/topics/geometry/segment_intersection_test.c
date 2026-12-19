// Do two line segments intersect? Four orientation tests, and a special case for points on one line.
#include <stdbool.h>

#include "algoviz/topic.h"

// Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
// It is the sign of a cross product: twice the signed area of the triangle a, b, c.
static int orientation(AvPlane *plane, AvTracer *t, const char *triple, int a, int b, int c) {
  av_plane_pair(plane, b, c);
  const double abx = av_plane_x(plane, b) - av_plane_x(plane, a);
  const double aby = av_plane_y(plane, b) - av_plane_y(plane, a);
  const double acx = av_plane_x(plane, c) - av_plane_x(plane, a);
  const double acy = av_plane_y(plane, c) - av_plane_y(plane, a);
  const double turn = abx * acy - aby * acx;
  const int sign = turn > 0 ? 1 : turn < 0 ? -1 : 0;
  av_set(t, triple, av_str(sign > 0 ? "left turn" : sign < 0 ? "right turn" : "collinear"));
  return sign;
}

static double smaller(double a, double b) { return b < a ? b : a; }
static double larger(double a, double b) { return a < b ? b : a; }

// Given that c is on the line through a and b: is it on the segment, between a and b?
static bool on_segment(const AvPlane *plane, int a, int b, int c) {
  const double x = av_plane_x(plane, c);
  const double y = av_plane_y(plane, c);
  const bool within_x = smaller(av_plane_x(plane, a), av_plane_x(plane, b)) <= x &&
                        x <= larger(av_plane_x(plane, a), av_plane_x(plane, b));
  const bool within_y = smaller(av_plane_y(plane, a), av_plane_y(plane, b)) <= y &&
                        y <= larger(av_plane_y(plane, a), av_plane_y(plane, b));
  return within_x && within_y;
}

// Do the segments pq and rs have at least one point in common?
static bool segments_intersect(AvPlane *plane, AvTracer *t, int p, int q, int r, int s) {
  const int pqr = orientation(plane, t, "PQR", p, q, r);
  const int pqs = orientation(plane, t, "PQS", p, q, s);
  const int rsp = orientation(plane, t, "RSP", r, s, p);
  const int rsq = orientation(plane, t, "RSQ", r, s, q);

  // The general case: each segment has its two ends strictly on opposite sides of the other's line.
  if (pqr * pqs < 0 && rsp * rsq < 0) {
    av_note(t, "R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross");
    return true;
  }
  // The special cases: an end on the other segment's line counts only if it is on the segment itself.
  if (pqr == 0 && on_segment(plane, p, q, r)) {
    av_note(t, "R is on the line PQ and between P and Q: the segments intersect");
    return true;
  }
  if (pqs == 0 && on_segment(plane, p, q, s)) {
    av_note(t, "S is on the line PQ and between P and Q: the segments intersect");
    return true;
  }
  if (rsp == 0 && on_segment(plane, r, s, p)) {
    av_note(t, "P is on the line RS and between R and S: the segments intersect");
    return true;
  }
  if (rsq == 0 && on_segment(plane, r, s, q)) {
    av_note(t, "Q is on the line RS and between R and S: the segments intersect");
    return true;
  }
  av_note(t, "Neither segment crosses the other or has an end on it: the segments do not intersect");
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  int number = 0;
  const AvJson *pairs = av_get(input, "pairs");
  for (int k = 0; k < av_len(pairs); k++) {
    const AvJson *pair = av_at(pairs, k);
    number++;
    av_set(t, "case", av_str(av_get_str(pair, "case")));
    const AvJson *ends = av_get(pair, "points");
    const int p = av_plane_add_labelled(plane, av_at_real(av_at(ends, 0), 0), av_at_real(av_at(ends, 0), 1), "P", "dot");
    const int q = av_plane_add_labelled(plane, av_at_real(av_at(ends, 1), 0), av_at_real(av_at(ends, 1), 1), "Q", "dot");
    const int r = av_plane_add_labelled(plane, av_at_real(av_at(ends, 2), 0), av_at_real(av_at(ends, 2), 1), "R", "dot");
    const int s = av_plane_add_labelled(plane, av_at_real(av_at(ends, 3), 0), av_at_real(av_at(ends, 3), 1), "S", "dot");
    const double first[] = {av_plane_x(plane, p), av_plane_y(plane, p), av_plane_x(plane, q), av_plane_y(plane, q)};
    const double second[] = {av_plane_x(plane, r), av_plane_y(plane, r), av_plane_x(plane, s), av_plane_y(plane, s)};
    const char *pq = av_format("segment PQ of pair %d", number);
    const char *rs = av_format("segment RS of pair %d", number);
    av_plane_path(plane, pq, first, 2, false, NULL);
    av_plane_path(plane, rs, second, 2, false, NULL);
    const char *verdict = segments_intersect(plane, t, p, q, r, s) ? "done" : "rejected";
    av_plane_path(plane, pq, first, 2, false, verdict);
    av_plane_path(plane, rs, second, 2, false, verdict);
  }
}

ALGOVIZ_TOPIC("geometry/segment-intersection-test", run);
