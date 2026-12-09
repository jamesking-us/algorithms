// Do two line segments intersect? Four orientation tests, and a special case for points on one line.
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
// It is the sign of a cross product: twice the signed area of the triangle a, b, c.
int orientation(TracedPlane& plane, Tracer& t, std::string_view triple, int a, int b, int c) {
  plane.pair(b, c);
  const double abx = plane.x(b) - plane.x(a);
  const double aby = plane.y(b) - plane.y(a);
  const double acx = plane.x(c) - plane.x(a);
  const double acy = plane.y(c) - plane.y(a);
  const double turn = abx * acy - aby * acx;
  const int sign = turn > 0 ? 1 : turn < 0 ? -1 : 0;
  t.set(triple, sign > 0 ? "left turn" : sign < 0 ? "right turn" : "collinear");
  return sign;
}

// Given that c is on the line through a and b: is it on the segment, between a and b?
bool on_segment(const TracedPlane& plane, int a, int b, int c) {
  const double x = plane.x(c);
  const double y = plane.y(c);
  const bool within_x = std::min(plane.x(a), plane.x(b)) <= x && x <= std::max(plane.x(a), plane.x(b));
  const bool within_y = std::min(plane.y(a), plane.y(b)) <= y && y <= std::max(plane.y(a), plane.y(b));
  return within_x && within_y;
}

// Do the segments pq and rs have at least one point in common?
bool segments_intersect(TracedPlane& plane, Tracer& t, int p, int q, int r, int s) {
  const int pqr = orientation(plane, t, "PQR", p, q, r);
  const int pqs = orientation(plane, t, "PQS", p, q, s);
  const int rsp = orientation(plane, t, "RSP", r, s, p);
  const int rsq = orientation(plane, t, "RSQ", r, s, q);

  // The general case: each segment has its two ends strictly on opposite sides of the other's line.
  if (pqr * pqs < 0 && rsp * rsq < 0) {
    t.note("R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross");
    return true;
  }
  // The special cases: an end on the other segment's line counts only if it is on the segment itself.
  if (pqr == 0 && on_segment(plane, p, q, r)) {
    t.note("R is on the line PQ and between P and Q: the segments intersect");
    return true;
  }
  if (pqs == 0 && on_segment(plane, p, q, s)) {
    t.note("S is on the line PQ and between P and Q: the segments intersect");
    return true;
  }
  if (rsp == 0 && on_segment(plane, r, s, p)) {
    t.note("P is on the line RS and between R and S: the segments intersect");
    return true;
  }
  if (rsq == 0 && on_segment(plane, r, s, q)) {
    t.note("Q is on the line RS and between R and S: the segments intersect");
    return true;
  }
  t.note("Neither segment crosses the other or has an end on it: the segments do not intersect");
  return false;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  int number = 0;
  for (const Json& pair : input["pairs"].as_array()) {
    number++;
    t.set("case", pair["case"].as_string());
    const Json& ends = pair["points"];
    const int p = plane.add(ends[0][0].as_double(), ends[0][1].as_double(), "P");
    const int q = plane.add(ends[1][0].as_double(), ends[1][1].as_double(), "Q");
    const int r = plane.add(ends[2][0].as_double(), ends[2][1].as_double(), "R");
    const int s = plane.add(ends[3][0].as_double(), ends[3][1].as_double(), "S");
    const std::vector<std::pair<double, double>> first{{plane.x(p), plane.y(p)}, {plane.x(q), plane.y(q)}};
    const std::vector<std::pair<double, double>> second{{plane.x(r), plane.y(r)}, {plane.x(s), plane.y(s)}};
    const std::string pq = "segment PQ of pair " + std::to_string(number);
    const std::string rs = "segment RS of pair " + std::to_string(number);
    plane.path(pq, first);
    plane.path(rs, second);
    const std::string verdict = segments_intersect(plane, t, p, q, r, s) ? "done" : "rejected";
    plane.path(pq, first, false, verdict);
    plane.path(rs, second, false, verdict);
  }
}

ALGOVIZ_TOPIC("geometry/segment-intersection-test", run);

}  // namespace
