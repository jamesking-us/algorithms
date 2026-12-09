// Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//
// Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
// num / den, so events are ordered by cross-multiplying integers. Floating point is used only
// to tell the plane where to draw.
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Kind { kLeft, kCrossing, kRight };

using Segment = std::array<std::int64_t, 4>;  // x1, y1, x2, y2 with x1 < x2

// Segment names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Positive when a -> b -> c turns left, negative when it turns right.
std::int64_t orient(std::int64_t ax, std::int64_t ay, std::int64_t bx, std::int64_t by, std::int64_t cx, std::int64_t cy) {
  return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

// Something happens where the sweep line reaches x = num / den (den > 0).
struct Event {
  std::int64_t num;
  std::int64_t den;
  Kind kind;
  int a;      // the segment; for a crossing, the one that is lower just before it
  int b;      // for a crossing, the one that is higher just before it
  int point;  // the point in the plane that marks it
};

// Segments in general position: none vertical, no shared endpoints, no endpoint on another
// segment, no three through one point, and no two events at the same x.
class Sweep {
 public:
  Sweep(Tracer& t, TracedPlane& plane, std::vector<Segment> segments)
      : t_(t), plane_(plane), seg_(std::move(segments)), known_(seg_.size(), std::vector<bool>(seg_.size(), false)) {}

  std::vector<std::pair<int, int>> run(const std::vector<int>& left_points, const std::vector<int>& right_points) {
    for (std::size_t s = 0; s < seg_.size(); s++) {
      const int k = static_cast<int>(s);
      schedule({seg_[s][0], 1, kLeft, k, -1, left_points[s]});
      schedule({seg_[s][2], 1, kRight, k, -1, right_points[s]});
    }
    while (!events_.empty()) {
      const Event event = events_.front();
      events_.erase(events_.begin());
      const double x = static_cast<double>(event.num) / static_cast<double>(event.den);
      plane_.path("sweep", {{x, plane_.y_min()}, {x, plane_.y_max()}}, false, "pivot");
      if (event.kind == kLeft) {
        arrive(event);
      } else if (event.kind == kRight) {
        leave(event);
      } else {
        cross(event);
      }
    }
    plane_.path("sweep", {});
    return crossings_;
  }

  void draw(int s, const std::optional<std::string>& state) {
    const Segment& g = seg_[static_cast<std::size_t>(s)];
    plane_.path(name(s), {{static_cast<double>(g[0]), static_cast<double>(g[1])}, {static_cast<double>(g[2]), static_cast<double>(g[3])}},
                false, state);
  }

 private:
  // Is segment s below segment u where the sweep line is, at x = num / den?
  bool lower(int s, int u, std::int64_t num, std::int64_t den) const {
    // On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
    const auto [sx1, sy1, sx2, sy2] = seg_[static_cast<std::size_t>(s)];
    const std::int64_t s_num = sy1 * (sx2 - sx1) * den + (num - sx1 * den) * (sy2 - sy1);
    const std::int64_t s_den = (sx2 - sx1) * den;
    const auto [ux1, uy1, ux2, uy2] = seg_[static_cast<std::size_t>(u)];
    const std::int64_t u_num = uy1 * (ux2 - ux1) * den + (num - ux1 * den) * (uy2 - uy1);
    const std::int64_t u_den = (ux2 - ux1) * den;
    return s_num * u_den < u_num * s_den;
  }

  // Put an event into the queue, keeping it ordered by x.
  void schedule(const Event& event) {
    std::size_t i = events_.size();
    while (i > 0 && event.num * events_[i - 1].den < events_[i - 1].num * event.den) i--;
    events_.insert(events_.begin() + static_cast<long>(i), event);
  }

  // A segment starts: put it in its place in the status and test it against its two new neighbours.
  void arrive(const Event& event) {
    const int s = event.a;
    plane_.mark(event.point, "visited");
    std::size_t i = 0;
    while (i < status_.size() && lower(status_[i], s, event.num, event.den)) i++;
    status_.insert(status_.begin() + static_cast<long>(i), s);
    draw(s, "active");
    show_status();
    if (i > 0) test(status_[i - 1], s, event);
    if (i + 1 < status_.size()) test(s, status_[i + 1], event);
  }

  // A segment ends: its two neighbours become neighbours of each other, so test them.
  void leave(const Event& event) {
    const int s = event.a;
    plane_.mark(event.point, "visited");
    const std::size_t i = static_cast<std::size_t>(std::find(status_.begin(), status_.end(), s) - status_.begin());
    status_.erase(status_.begin() + static_cast<long>(i));
    draw(s, "done");
    show_status();
    if (0 < i && i < status_.size()) test(status_[i - 1], status_[i], event);
  }

  // Two neighbours cross: report it, swap them, and test each against its new neighbour.
  void cross(const Event& event) {
    const int a = event.a;
    const int b = event.b;
    plane_.mark(event.point, "path");
    crossings_.emplace_back(a, b);
    t_.set("crossings", static_cast<int>(crossings_.size()));
    const std::size_t i = static_cast<std::size_t>(std::find(status_.begin(), status_.end(), a) - status_.begin());
    status_[i] = b;
    status_[i + 1] = a;
    show_status();
    if (i > 0) test(status_[i - 1], b, event);
    if (i + 2 < status_.size()) test(a, status_[i + 2], event);
  }

  // Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep?
  void test(int s, int u, const Event& now) {
    tested_++;
    t_.set("pairs tested", tested_);
    draw(s, "frontier");
    draw(u, "frontier");
    const auto [ax, ay, bx, by] = seg_[static_cast<std::size_t>(s)];
    const auto [cx, cy, dx, dy] = seg_[static_cast<std::size_t>(u)];
    // They cross when each segment's ends lie on opposite sides of the other one.
    const bool crossing = ((orient(ax, ay, bx, by, cx, cy) > 0) != (orient(ax, ay, bx, by, dx, dy) > 0)) &&
                          ((orient(cx, cy, dx, dy, ax, ay) > 0) != (orient(cx, cy, dx, dy, bx, by) > 0));
    std::vector<bool>& row = known_[static_cast<std::size_t>(s)];
    if (crossing && !row[static_cast<std::size_t>(u)]) {
      // The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
      std::int64_t den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
      const std::int64_t t_num = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx);
      std::int64_t x_num = ax * den + (bx - ax) * t_num;
      std::int64_t y_num = ay * den + (by - ay) * t_num;
      if (den < 0) {
        den = -den;
        x_num = -x_num;
        y_num = -y_num;
      }
      // Only a crossing to the right of the sweep line is news: those to the left are done.
      if (x_num * now.den > now.num * den) {
        row[static_cast<std::size_t>(u)] = true;
        known_[static_cast<std::size_t>(u)][static_cast<std::size_t>(s)] = true;
        const int point = plane_.add(static_cast<double>(x_num) / static_cast<double>(den),
                                     static_cast<double>(y_num) / static_cast<double>(den), std::nullopt, "diamond");
        plane_.mark(point, "frontier");
        schedule({x_num, den, kCrossing, s, u, point});
      }
    }
    draw(s, "active");
    draw(u, "active");
  }

  void show_status() {
    std::string text;
    for (int s : status_) text += (text.empty() ? "" : ", ") + name(s);
    t_.set("status", text.empty() ? "empty" : text);
  }

  Tracer& t_;
  TracedPlane& plane_;
  std::vector<Segment> seg_;
  std::vector<int> status_;  // the segments the sweep line cuts, from bottom to top
  std::vector<Event> events_;  // in increasing x: the sweep takes the first
  std::vector<std::vector<bool>> known_;  // crossings already scheduled
  int tested_ = 0;
  std::vector<std::pair<int, int>> crossings_;
};

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<Segment> segments;
  for (const Json& g : input["segments"].as_array()) {
    const Segment s = {g[0].as_int(), g[1].as_int(), g[2].as_int(), g[3].as_int()};
    segments.push_back(s[0] < s[2] ? s : Segment{s[2], s[3], s[0], s[1]});
  }
  std::vector<int> left_points;
  std::vector<int> right_points;
  for (std::size_t s = 0; s < segments.size(); s++) {
    left_points.push_back(plane.add(static_cast<double>(segments[s][0]), static_cast<double>(segments[s][1]),
                                    name(static_cast<int>(s))));
    right_points.push_back(plane.add(static_cast<double>(segments[s][2]), static_cast<double>(segments[s][3])));
  }
  const int count = static_cast<int>(segments.size());
  Sweep sweep(t, plane, segments);
  for (int s = 0; s < count; s++) sweep.draw(s, std::nullopt);
  t.set("brute force", count * (count - 1) / 2);
  t.set("pairs tested", 0);
  t.set("crossings", 0);
  sweep.run(left_points, right_points);
}

ALGOVIZ_TOPIC("geometry/sweep-line-intersections", run)

}  // namespace
